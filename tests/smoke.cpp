#include "stdafx.h"
#include <filesystem>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#include <sndfile.h>
#include "filters/ConvolutionConfig.h"
#include <fstream>
#include <immintrin.h>
#include "helpers/ConfigProfileHelper.h"
#include <mpParser.h>
#include "FilterEngine.h"
#include "filters/loudnessCorrection/LoudnessCorrectionFilter.h"
#include "helpers/LogHelper.h"
#include "helpers/MemoryHelper.h"
#include "helpers/RegistryHelper.h"
#include "helpers/ChannelHelper.h"
#include "helpers/VSTPluginLibrary.h"
#include <objbase.h>
#include <thread>
#include <algorithm>

constexpr unsigned frames = 4800;

static std::vector<float> render(const wchar_t* path)
{
    FilterEngine engine;
    engine.initialize(48000, 2, 2, 2, 3, frames, path);
    std::vector<float> input(frames * 2), output(frames * 2);
    for (unsigned i = 0; i < frames; ++i)
    {
        input[2*i] = float(0.5 * sin(2 * M_PI * i / 48));
        input[2*i+1] = 0.25f;
    }
    engine.getParser()->SetExpr(L"b");
    if (engine.getParser()->Eval().GetFloat() != 5)
        throw std::runtime_error("Eval semicolon delimiter failed");
    engine.process(output.data(), input.data(), frames);
    return output;
}

namespace fs = std::filesystem;

static void check(bool condition, const char* what)
{
    if (!condition)
        throw std::runtime_error(what);
}

static void init(FilterEngine& engine, const fs::path& dir, bool capture, bool live = false)
{
    engine.setDeviceInfo(capture, true, L"Test", L"", L"", L"");
    if (live)
        engine.enableDirectoryWatching();
    engine.initialize(48000, 2, 2, 2, 3, frames, dir.wstring());
    auto parser = engine.getParser();
    parser->SetExpr(L"deviceIsCapture");
    check(parser->Eval().GetFloat() == int(capture), "deviceIsCapture");
    parser->SetExpr(L"configRole");
    check(parser->Eval().GetString() == (capture ? L"capture" : L"playback"), "configRole");
}

static void gain(FilterEngine& engine, double db)
{
    std::vector<float> data(frames * 2, 1);
    engine.process(data.data(), data.data(), frames);
    check(fabs(data.back() - pow(10., db / 20)) < 1e-5, "profile gain");
}

static void safety(FilterEngine& engine)
{
    float data[] = {NAN, INFINITY, -INFINITY, 1};
    float out[4];
    unsigned original = _mm_getcsr();
    unsigned csr = original & ~unsigned(_MM_FLUSH_ZERO_ON | _MM_DENORMALS_ZERO_ON);
    _mm_setcsr(csr);
    engine.process(out, data, 2);
    check(_mm_getcsr() == csr, "interleaved MXCSR");
    check(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] > 0, "interleaved sanitizer");
    float* planes[] = {data, data + 2};
    _mm_setcsr(csr);
    engine.process(planes, planes, 2);
    check(_mm_getcsr() == csr, "planar MXCSR");
    _mm_setcsr(original);
    check(data[0] == 0 && data[1] == 0 && data[2] == 0 && data[3] > 0, "planar sanitizer");
}

static void copyTests(const fs::path& path)
{
    for (unsigned channels : {2u, 6u})
    {
        struct Case { const char* expression; float stereo, surround; };
        for (auto test : {Case{"L=C", 0, .25f}, Case{"L=3", 0, .25f}, Case{"L=0.5*C+R", .125f, .25f},
                          Case{"L=0.5", .5f, .5f}, Case{"L=R", .125f, .125f}})
        {
            std::ofstream(path) << "Copy: " << test.expression << "\n";
            FilterEngine engine;
            engine.initialize(48000, channels, channels, channels, 0, 1, path.wstring());
            float data[6] = {.75f, .125f, .25f};
            engine.process(data, data, 1);
            check(data[0] == (channels == 2 ? test.stereo : test.surround), test.expression);
            float silence[6]{};
            engine.process(silence, silence, 1);
            check(silence[0] == (test.stereo == .5f ? .5f : 0.f), "Copy silence");
        }
    }
}

static void atomicReload(const fs::path& dir)
{
    fs::create_directory(dir);
    auto root = dir / "playback_config.txt", include = dir / "gain.txt";
    std::ofstream(root) << "Preamp: 0 dB\nInclude: gain.txt\n";
    std::ofstream(include) << "Preamp: -12 dB\n";
    {
        HANDLE lock = CreateFileW(include.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        check(lock != INVALID_HANDLE_VALUE, "initial include lock");
        FilterEngine startup;
        init(startup, dir, false, true);
        gain(startup, 0);
        CloseHandle(lock);
        for (int i = 0; i < 500 && !startup.getReloadCount(); ++i)
            Sleep(10);
        check(startup.getReloadCount() == 1, "initial lock recovery");
        gain(startup, -12);
    }
    FilterEngine engine;
    init(engine, dir, false, true);
    auto verify = [&](float expected, bool transitioning = false) {
        std::vector<float> data(frames * 2, .25f);
        engine.process(data.data(), data.data(), frames);
        for (size_t i = transitioning ? 960 : 0; i < data.size(); ++i)
            check(fabs(data[i] - expected) < 1e-5, "partial reload or wrong gain");
    };
    auto wait = [&](unsigned count) {
        for (int i = 0; i < 500 && engine.getReloadCount() < count; ++i)
            Sleep(10);
        check(engine.getReloadCount() == count, "retry timeout or duplicate");
    };
    for (unsigned edit = 0; edit < 2; ++edit)
    {
        HANDLE file = CreateFileW(include.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        check(file != INVALID_HANDLE_VALUE, "exclusive include lock");
        if (edit)
        {
            const char change[] = "Preamp: -6 dB\n";
            DWORD bytes;
            check(WriteFile(file, change, sizeof(change)-1, &bytes, nullptr) && SetEndOfFile(file), "locked edit");
        }
        std::ofstream(root, std::ios::app) << "# save\n";
        for (int i = 0; i < 16; ++i)
        {
            Sleep(50);
            verify(.0627972f);
        }
        CloseHandle(file);
        wait(edit + 1);
        verify(edit ? .125297f : .0627972f, edit != 0);
    }
    std::ofstream(root, std::ios::trunc).close();
    wait(3);
    verify(.25f, true);
    std::ofstream(dir / "capture_config.txt") << "Preamp: -9 dB\n";
    Sleep(600);
    check(engine.getReloadCount() == 3, "capture reloaded playback");
    std::ofstream(root) << "Preamp: -1 dB\n";
    wait(4);
    for (int i = 0; i < 20; ++i)
        std::ofstream(root) << "Preamp: -" << i << " dB\n";
    Sleep(50); // Destroy while a transition is queued and the watcher may be waiting.
}

static void profiles(const fs::path& dir)
{
    auto legacy = dir / "config.txt";
    auto playback = dir / "playback_config.txt";
    auto capture = dir / "capture_config.txt";
    auto include = dir / "mic.txt";
    auto clean = dir / "clean";
    check(ConfigProfile::ensureDualConfigFiles(clean.wstring()), "starter creation");
    check(fs::exists(clean / "playback_config.txt") && fs::exists(clean / "capture_config.txt"), "starter files");
    {
        std::ofstream(clean / "playback_config.txt") << "\xEF\xBB\xBFPreamp: -4 dB\nInclude:   \nInclude: sub/gain.txt \t\n";
        fs::create_directory(clean / "sub");
        std::ofstream(clean / "sub/gain.txt") << "Preamp: -2 dB\n";
        FilterEngine engine;
        init(engine, clean, false);
        gain(engine, -6);
        fs::last_write_time(clean, fs::last_write_time(clean) - std::chrono::seconds(2));
        check(!engine.hasWatchedFilesChanged(), "empty include watched directory");
    }
    std::ofstream(legacy) << "Preamp: -6 dB\n";
    {
        FilterEngine p, c;
        init(p, dir, false);
        init(c, dir, true);
        gain(p, -6);
        gain(c, 0);
        safety(c);
        check(ConfigProfile::ensureDualConfigFiles(dir.wstring()), "migration");
        check(p.hasWatchedFilesChanged() && c.hasWatchedFilesChanged(), "root creation");
        for (auto path : {legacy, playback})
        {
            std::string line;
            std::getline(std::ifstream(path), line);
            check(line == "Preamp: -6 dB", "legacy copy");
        }
    }
    std::ofstream(capture) << "Include: mic.txt\n";
    std::ofstream(include) << "Preamp: +3 dB\n";
    check(ConfigProfile::ensureDualConfigFiles(dir.wstring()), "idempotent migration");
    {
        FilterEngine p, c;
        init(p, dir, false);
        init(c, dir, true);
        gain(p, -6);
        gain(c, 3);
        safety(p);
        // -6 dB takes the smallest normal below the normal range (FTZ).
        // +3 dB would turn the largest subnormal into a normal value (DAZ).
        unsigned saved = _mm_getcsr();
        _mm_setcsr(saved & ~unsigned(_MM_FLUSH_ZERO_ON | _MM_DENORMALS_ZERO_ON));
        float tiny[] = {FLT_MIN, FLT_MIN};
        p.process(tiny, tiny, 1);
        check(tiny[0] == 0, "FTZ inactive");
        float denormal[] = {std::nextafter(FLT_MIN, 0.f), 0};
        float* channels[] = {denormal, denormal + 1};
        c.process(channels, channels, 1);
        check(denormal[0] == 0, "DAZ inactive");
        _mm_setcsr(saved);
        std::ofstream(include, std::ios::app) << "# changed\n";
        check(!p.hasWatchedFilesChanged() && c.hasWatchedFilesChanged(), "capture include isolation");
    }
    {
        FilterEngine p, c;
        init(p, dir, false);
        init(c, dir, true);
        std::ofstream(playback, std::ios::app) << "# changed\n";
        check(p.hasWatchedFilesChanged() && !c.hasWatchedFilesChanged(), "playback isolation");
        c.watchFile((dir / "external").wstring());
        std::ofstream(dir / "external") << "test";
        check(c.hasWatchedFilesChanged(), "external creation");
    }
    FilterEngine p, c;
    init(p, dir, false, true);
    init(c, dir, true, true);
    auto wait = [](FilterEngine& engine, unsigned count)
    {
        for (int i = 0; i < 500 && engine.getReloadCount() < count; ++i)
            Sleep(10);
        check(engine.getReloadCount() == count, "live reload timeout or duplicate");
    };
    std::ofstream(include) << "Preamp: -12 dB\n# live\n";
    wait(c, 1);
    gain(c, -12);
    Sleep(600);
    check(p.getReloadCount() == 0, "playback cross-reload");
    std::ofstream(playback) << "Preamp: -9 dB\n";
    wait(p, 1);
    gain(p, -9);
    Sleep(600);
    check(c.getReloadCount() == 1, "capture cross-reload");
    std::ofstream(capture) << "Preamp: +1 dB\n";
    wait(c, 2);
    gain(c, 1);
    Sleep(600);
    check(p.getReloadCount() == 1, "capture root isolation");
}

static void writeIR(const fs::path& path, int channels, int rate, const std::vector<float>& data)
{
    SF_INFO info = {};
    info.channels = channels;
    info.samplerate = rate;
    info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
    auto file = sf_wchar_open(path.c_str(), SFM_WRITE, &info);
    check(file != nullptr, "create IR");
    auto written = sf_write_float(file, data.data(), data.size());
    check(sf_close(file) == 0 && size_t(written) == data.size(), "write IR");
}

static void convolution(const fs::path& dir)
{
    fs::create_directory(dir);
    const auto path = dir / "room ir.wav";
    const auto config = dir / "playback_config.txt";
    std::ofstream(dir / "capture_config.txt") << "Preamp: 0 dB\n";
    auto options = ConvolutionConfig::parse(L"mOdE=Direct fILE=音乐\\room ir.wav");
    check(options.path == L"音乐\\room ir.wav" && options.mode == ConvolutionMode::Direct &&
          ConvolutionConfig::parse(options.serialize()).path == options.path, "config round trip");
    check(ConvolutionConfig::parse(L"room ir.wav").serialize() == L"room ir.wav", "legacy config");

    std::vector<float> ir(4 * 32);
    ir[0] = .8f;
    ir[5*4+1] = .3f;
    ir[10*4+2] = .2f;
    ir[3*4+3] = .7f;
    writeIR(path, 4, 48000, ir);

    auto run = [&](const char* parameters, unsigned channels, std::vector<float> signal, bool variable)
    {
        std::ofstream(config) << "Convolution: " << parameters << "\n";
        FilterEngine engine;
        engine.setDeviceInfo(false, true, L"Test", L"", L"", L"");
        engine.initialize(48000, channels, channels, channels, channels == 2 ? 3 : 51, 256, dir.wstring());
        unsigned pos = 0;
        for (unsigned n : variable ? std::vector<unsigned>{128,256,300,17,323} :
                                     std::vector<unsigned>{256,256,256,256})
        {
            float* buffer = signal.data() + pos * channels;
            engine.process(buffer, buffer, n);
            pos += n;
        }
        return signal;
    };
    auto verify = [](const std::vector<float>& actual, const std::vector<float>& expected, const char* name)
    {
        for (size_t i = 0; i < actual.size(); ++i)
            if (!(fabs(actual[i] - expected[i]) < 1e-5))
            {
                fprintf(stderr, "%s sample %zu: got %g expected %g\n", name, i, actual[i], expected[i]);
                throw std::runtime_error(name);
            }
    };
    auto matrix = [&](const char* params, float left, float right, bool alternate, bool variable, unsigned channels)
    {
        std::vector<float> x(1024 * channels), y(x.size());
        for (unsigned i = 0; i < 1024; ++i)
        {
            float l = x[i*channels] = left * (variable ? float(sin(.1*i)) : float(i == 0));
            float r = x[i*channels+1] = right * (variable ? float(cos(.2*i)) : float(i == 0));
            y[i*channels] += .8f*l;
            if (i+3 < 1024) y[(i+3)*channels+1] += .7f*r;
            if (i+5 < 1024) y[(i+5)*channels+!alternate] += .3f*(alternate ? r : l);
            if (i+10 < 1024) y[(i+10)*channels+alternate] += .2f*(alternate ? l : r);
            for (unsigned c = 2; c < channels; ++c)
                y[i*channels+c] = x[i*channels+c] = .125f*c;
        }
        verify(run(params, channels, x, variable), y, params);
    };
    matrix("room ir.wav", 1, 0, false, false, 2);
    matrix("room ir.wav", 0, 1, false, false, 2);
    matrix("room ir.wav", 1, .5f, false, true, 2);
    matrix("Mode=TrueStereo Layout=LL_RL_LR_RR File=\"room ir.wav\"", 1, .5f, true, false, 2);
    matrix("Mode=TrueStereo File=room ir.wav", 1, .5f, false, true, 4);
    for (unsigned channels : {2u, 4u})
    {
        std::vector<float> x(1024 * channels), y(x.size());
        for (unsigned c = 0; c < channels; ++c)
        {
            x[c] = .2f*(c+1);
            for (unsigned i = 0; i < 32; ++i)
                y[i*channels+c] = x[c]*ir[i*4+c];
        }
        verify(run(channels == 2 ? "Mode=Direct File=room ir.wav" : "room ir.wav", channels, x, true),
               y, "direct");
    }
    {
        FilterEngine playback, capture;
        init(playback, dir, false);
        init(capture, dir, true);
        check(!playback.hasWatchedFilesChanged(), "IR baseline");
        ir.resize(256);
        writeIR(path, 4, 48000, ir);
        check(playback.hasWatchedFilesChanged() && !capture.hasWatchedFilesChanged(), "IR watch isolation");
    }
    // Odd capacity, oversized planar callback and a delayed second partition.
    ir.assign(2 * 300, 0);
    ir[0] = .25f;
    ir[2*270+1] = .75f;
    writeIR(path, 2, 48000, ir);
    {
        FilterEngine engine;
        engine.setDeviceInfo(false, true, L"Test", L"", L"", L"");
        engine.initialize(48000, 2, 2, 2, 3, 255, dir.wstring());
        std::vector<float> left(600), right(600), expected(600);
        left[0] = right[0] = 1;
        float* planes[] = {left.data(), right.data()};
        engine.process(planes, planes, 600);
        expected[0] = .25f;
        verify(left, expected, "planar left");
        expected[0] = 0;
        expected[270] = .75f;
        verify(right, expected, "planar right");
    }
    ir.assign(700, 0);
    ir[441] = .5f;
    writeIR(path, 1, 44100, ir);
    std::vector<float> x(2048);
    x[0] = 1;
    auto y = run("room ir.wav", 2, x, true);
    double dc = 0, tone = 0;
    for (unsigned i = 0; i < 1024; ++i)
    {
        dc += y[2*i];
        tone += y[2*i]*cos(2*M_PI*i/48);
        check(fabs(y[2*i+1]) < 1e-6 && (i == 480 || fabs(y[2*i]) < .1), "IR timing");
    }
    check(y[960] > .45 && fabs(dc-.5) < 1e-5 && fabs(tone-.5) < 1e-5, "IR resampling gain");
}

// Exercise the local DLL directly, without registering it or binding an endpoint.
static void lifetimeTests(const fs::path& path)
{
    auto dll = LoadLibraryW(path.c_str());
    check(dll != nullptr, "load local APO");
    using GetFactory = HRESULT (STDAPICALLTYPE *)(REFCLSID, REFIID, void**);
    auto getFactory = reinterpret_cast<GetFactory>(GetProcAddress(dll, "DllGetClassObject"));
    IClassFactory* factory = nullptr;
    check(getFactory && SUCCEEDED(getFactory(EQUALIZERAPO_POST_MIX_GUID, IID_PPV_ARGS(&factory))), "factory");
    IUnknown* apo = nullptr;
    check(SUCCEEDED(factory->CreateInstance(nullptr, IID_PPV_ARGS(&apo))), "APO creation");
    for (IUnknown* object : {apo, static_cast<IUnknown*>(factory)})
        check(object->AddRef() == 2 && object->Release() == 1 && object->Release() == 0, "COM reference counts");
    FreeLibrary(dll);
}

static void concurrentLogging(const fs::path& path)
{
    FILE* file = _wfopen(path.c_str(), L"wt");
    check(file != nullptr, "open log");
    LogHelper::reset();
    LogHelper::set(file, false, true, false);
    std::thread writers[4];
    for (auto& writer : writers)
        writer = std::thread([file] {
            for (int i = 0; i < 32; ++i)
            {
                LogHelper::set(file, false, true, false);
                LogFStatic(L"%s", L"entry");
            }
        });
    for (auto& writer : writers) writer.join();
    for (int i = 0; i < 65; ++i)
        LogHelper::logAsync(__FILE__, __LINE__, nullptr, L"queued %s");
    LogHelper::flushAsync();
    LogHelper::flushAsync();
    LogHelper::logAsync(__FILE__, __LINE__, nullptr, L"reused");
    LogHelper::flushAsync();
    LogHelper::set(stderr, false, true, false);
    fclose(file);
    std::ifstream log(path);
    std::string line;
    for (int i = 0; i < 128; ++i)
        check(std::getline(log, line) && line == "entry", "serialized logging");
    for (int i = 0; i < 64; ++i)
        check(std::getline(log, line) && line == "queued %s", "async message");
    check(std::getline(log, line) && line == "Dropped 1 audio diagnostics", "async overflow");
    check(std::getline(log, line) && line == "reused" && !std::getline(log, line), "async slot reuse");
}

#include "james.inc"
#include "filters/BiQuadFilter.h"
#include "filters/IIRFilter.h"

static void recursiveRecovery(const fs::path &path)
{
    static constexpr unsigned n = 2048;
    auto inject = [](float *left, unsigned stride) {
        left[32*stride] = NAN;
        left[64*stride] = INFINITY;
        left[96*stride] = -INFINITY;
    };
    auto verify = [](float *left, float *right, float *reference, unsigned stride) {
        for (unsigned i = 0; i < n; ++i)
        {
            unsigned j = i*stride;
            check(std::isfinite(left[j]) && right[j] == reference[j], "recursive channel isolation");
            if (i >= n-256)
                check(std::abs(left[j]) > .01f && std::abs(left[j]-right[j]) < .001f, "recursive recovery");
        }
    };
    for (auto config : {"Filter: ON PK Fc 1000 Hz Gain 6 dB Q 1",
                        "Filter: ON IIR Order 2 Coefficients 1 0 0 1 -0.7 0.2"})
    {
        std::ofstream(path) << config << '\n';
        for (bool planar : {false, true})
        {
            float data[2][2*n];
            for (unsigned k = 0; k < 2; ++k)
            {
                FilterEngine engine;
                engine.initialize(48000, 2, 2, 2, 3, n, path.wstring());
                std::fill_n(data[k], 2*n, .25f);
                if (k) inject(data[k], planar ? 1 : 2);
                float *planes[] = {data[k], data[k]+n};
                if (planar) engine.process(planes, planes, n);
                else engine.process(data[k], data[k], n);
            }
            unsigned r = planar ? n : 1;
            verify(data[1], data[1]+r, data[0]+r, planar ? 1 : 2);
        }
    }
    auto direct = [&](IFilter &filter) {
        float data[2][2*n];
        for (unsigned k = 0; k < 2; ++k)
        {
            filter.initialize(48000, n, {L"L", L"R"});
            std::fill_n(data[k], 2*n, .25f);
            if (k) inject(data[k], 1);
            float *planes[] = {data[k], data[k]+n};
            filter.process(planes, planes, n);
        }
        verify(data[1], data[1]+n, data[0]+n, 1);
    };
    BiQuadFilter peak(BiQuad::PEAKING, 6, 1000, 1, false, false);
    IIRFilter iir({1, 0, 0, 1, -.7, .2}), invalid({2, NAN, 1, 0});
    direct(peak);
    direct(iir);
    direct(invalid);
    IIRFilter overflow({2, 0, 1, -.5});
    overflow.initialize(48000, 3, {L"L", L"R"});
    float l[] = {.25f, FLT_MAX, .25f}, r[] = {.25f, .25f, .25f};
    float *planes[] = {l, r};
    overflow.process(planes, planes, 3);
    check(l[1] == 0 && l[2] == .5f && r[2] == .875f, "IIR overflow reset isolation");
    BiQuad biquad;
    double coefficients[] = {1, 0, 0, 0};
    biquad.setCoefficients(coefficients, 2);
    biquad.process(.25);
    check(biquad.process(DBL_MAX) == 0 && biquad.process(.25) == .5, "biquad overflow reset");
}

static void benchmarkRegression(const fs::path &exe, const fs::path &dir)
{
    if (!fs::exists(exe)) return;
    fs::create_directory(dir);
    std::ofstream(dir / "playback_config.txt") << "Preamp: +12 dB\n";
    auto input = dir / "input.wav";
    SF_INFO info{};
    info.channels = 2;
    info.samplerate = 48000;
    info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
    auto file = sf_wchar_open(input.c_str(), SFM_WRITE, &info);
    float samples[] = {.35f, -.35f, .35f, -.35f};
    check(file && sf_writef_float(file, samples, 2) == 2 && !sf_close(file), "benchmark fixture");
    auto run = [&]() {
        STARTUPINFOW startup{sizeof(STARTUPINFOW)};
        PROCESS_INFORMATION process{};
        wchar_t command[] = L"Benchmark.exe --nopause --config-dir . -i input.wav -o output.wav";
        check(CreateProcessW(exe.c_str(), command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                             nullptr, dir.c_str(), &startup, &process), "launch benchmark");
        CloseHandle(process.hThread);
        DWORD code = STILL_ACTIVE;
        if (WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0)
            GetExitCodeProcess(process.hProcess, &code);
        else
            TerminateProcess(process.hProcess, 2);
        CloseHandle(process.hProcess);
        return code;
    };
    check(run() == 0, "benchmark export");
    info = {};
    file = sf_wchar_open((dir / "output.wav").c_str(), SFM_READ, &info);
    check(file && info.channels == 2 && sf_readf_float(file, samples, 2) == 2 && !sf_close(file)
          && samples[0] > .99f && samples[1] < -.99f, "PCM16 overload polarity");
    fs::resize_file(input, fs::file_size(input) - 8);
    check(run() == 1, "truncated WAV must fail promptly");
}

static void auditRegressionTests(const fs::path& dir)
{
    check(RegistryHelper::isWindowsVersionAtLeast(10, 0), "Windows 10 or later");
    check(!RegistryHelper::isWindowsVersionAtLeast(99, 0), "future Windows version");
    {
        LoudnessCorrectionFilter unused(LoudnessCorrectionFilter::FilterParameters{});
    }

    const auto path = dir / "pass-through.txt";
    for (const char* config : {"Delay: 0 ms", "Filter: ON IIR Order 2 Coefficients 1 0 0 0 0 0"})
    {
        std::ofstream(path) << config << '\n';
        FilterEngine engine;
        engine.initialize(48000, 2, 2, 2, 3, frames, path.wstring());
        std::vector<float> input(frames * 2), output(frames * 2);
        for (unsigned i = 0; i < input.size(); ++i)
            input[i] = float(int(i % 17) - 8) / 16;
        const auto expected = input;
        engine.process(output.data(), input.data(), frames);
        check(output == expected, config);
    }

    // GraphicEQ duplicate / non-positive frequencies must stay finite and non-silent.
    {
        const auto geqPath = dir / "graphiceq_dup.txt";
        std::ofstream(geqPath) << "GraphicEQ: 0 5; -10 3; 1000 0; 1000 -6; 2000 2\n";
        FilterEngine engine;
        engine.initialize(48000, 2, 2, 2, 3, frames, geqPath.wstring());
        std::vector<float> input(frames * 2), output(frames * 2);
        for (unsigned i = 0; i < frames; ++i)
        {
            const float s = float(0.25 * sin(2.0 * M_PI * 1000.0 * i / 48000.0));
            input[2 * i] = s;
            input[2 * i + 1] = s;
        }
        engine.process(output.data(), input.data(), frames);
        double energy = 0.0;
        for (float v : output)
        {
            check(std::isfinite(v), "GraphicEQ duplicate freq non-finite");
            energy += double(v) * double(v);
        }
        check(energy > 1e-3, "GraphicEQ duplicate freq muted output");
    }

    // ConvolutionConfig::parse must safely handle empty and whitespace-only strings.
    check(ConvolutionConfig::parse(L"").path.empty(), "ConvolutionConfig empty");
    check(ConvolutionConfig::parse(L"   \t\r\n ").path.empty(), "ConvolutionConfig whitespace");

    // ChannelHelper::getChannelIndex must handle empty string safely.
    check(ChannelHelper::getChannelIndex(L"", {L"L", L"R"}) == -1, "ChannelHelper empty word");

    // ParameterArchive::getSerializedParameters must serialize wchar_t bytes, not sizeof(std::wstring).
    {
        LoudnessCorrectionFilter::FilterParameters params;
        params.state = true;
        params.referenceLevel = -10.0f;
        params.referenceOffset = 5.0f;
        params.attenuation = 0.5f;
        auto bytes = params.serialize();
        check(!bytes.empty() && bytes.size() % sizeof(wchar_t) == 0 && bytes.size() < 512, "ParameterArchive byte size");
        std::wstring text(reinterpret_cast<const wchar_t*>(bytes.data()), bytes.size() / sizeof(wchar_t));
        check(text.find(L"State") != std::wstring::npos && text.find(L"Attenuation") != std::wstring::npos, "ParameterArchive contents");
        LoudnessCorrectionFilter::FilterParameters roundTrip(text);
        check(roundTrip.isInitialized() && roundTrip.state == params.state
            && roundTrip.referenceLevel == params.referenceLevel
            && roundTrip.referenceOffset == params.referenceOffset, "ParameterArchive round-trip");
    }

    // Invalid regexes in If/Eval must throw ParserError (handled by FilterEngine), not crash.
    {
        const auto regexPath = dir / "invalid_regex.txt";
        std::ofstream(regexPath)
            << "If: regexSearch(\"[unclosed\", deviceName)\n"
            << "Preamp: -12 dB\n"
            << "EndIf:\n"
            << "Eval: regexReplace(\"[unclosed\", \"a\", \"b\")\n"
            << "Preamp: -6 dB\n";
        FilterEngine engine;
        engine.initialize(48000, 2, 2, 2, 3, frames, regexPath.wstring());
        gain(engine, -6);
    }

    // Invalid BiQuad/Preamp/IIR parameters must pass through safely without NaN/crash/OOB.
    {
        const auto badFilterPath = dir / "invalid_filters.txt";
        for (const char* cfg : {
            "Filter: ON PK Fc -10 Hz Gain 6 dB Q 1",
            "Filter: ON PK Fc . Hz Gain 6 dB Q 1",
            "Filter: ON PK Fc 24000 Hz Gain 6 dB BW Oct 1",
            "Filter: ON LS 24 dB Fc 100 Hz Gain 30 dB",
            "Preamp: inf dB",
            "Preamp: nan dB",
            "Filter: ON IIR Order 2147483649 Coefficients 1 0 1 0"
        })
        {
            std::ofstream(badFilterPath) << cfg << '\n';
            FilterEngine engine;
            engine.initialize(48000, 2, 2, 2, 3, frames, badFilterPath.wstring());
            std::vector<float> input(frames * 2), output(frames * 2);
            for (unsigned i = 0; i < input.size(); ++i)
                input[i] = float(int(i % 17) - 8) / 16.0f;
            engine.process(output.data(), input.data(), frames);
            for (float v : output)
                check(std::isfinite(v), cfg);
            if (std::string(cfg).find("LS 24 dB") == std::string::npos)
                check(output == input, cfg);
        }
    }

    // Missing VST plugin must log safely (no std::wstring %s UB) and defaultPluginPath must not throw.
    {
        check(!VSTPluginLibrary::getDefaultPluginPath().empty(), "VST defaultPluginPath empty");
        const auto vstPath = dir / "missing_vst.txt";
        std::ofstream(vstPath) << "VSTPlugin: Library missing_plugin_does_not_exist.dll\n";
        FilterEngine engine;
        engine.initialize(48000, 2, 2, 2, 3, frames, vstPath.wstring());
        gain(engine, 0);
    }
}

int wmain(int argc, wchar_t** argv)
{
    const auto path = argc == 2 ? std::filesystem::absolute(argv[1])
                                : std::filesystem::absolute(argv[0]).parent_path() / "smoke.txt";
    MemoryHelper::free(nullptr);
    LogHelper::set(stderr, false, true, false);
    auto dir = std::filesystem::temp_directory_path() / ("eapo-" + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(dir)) return 4;
    try
    {
        benchmarkRegression(fs::absolute(argv[0]).parent_path() / "Benchmark.exe", dir / "benchmark");
        recursiveRecovery(dir / "recursive.txt");
        auditRegressionTests(dir);
        lifetimeTests(fs::absolute(argv[0]).parent_path() / "EqualizerAPO.dll");
        concurrentLogging(dir / "test.log");
        copyTests(dir / "copy.txt");
        atomicReload(dir / "reload");
        companderTiming(dir / "timing.txt");
        jamesTests(dir / "james");
        profiles(dir);
        convolution(dir / "convolution");
    }
    catch (const std::exception& error)
    {
        fprintf(stderr, "Engine test failed: %s\n", error.what());
        fs::remove_all(dir);
        return 5;
    }
    fs::remove_all(dir);
    auto output = render(path.c_str());
    if (output != render(path.c_str())) return 3;
    // After settling, the peak adds 3 dB at 1 kHz and leaves DC unchanged.
    for (unsigned i = frames / 2; i < frames; ++i)
    {
        double tone = 0.5 * sin(2 * M_PI * i / 48) * pow(10., -3./20);
        double dc = 0.25 * pow(10., -6./20);
        if (!(fabs(output[2*i] - tone) < 1e-4 && fabs(output[2*i+1] - dc) < 1e-4))
        {
            fprintf(stderr, "Frame %u: expected %g %g, got %g %g\n",
                    i, tone, dc, output[2*i], output[2*i+1]);
            return 1;
        }
    }
    puts("PASS: deterministic stereo output, -3 dB at 1 kHz and -6 dB at DC");
}

