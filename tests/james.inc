#include "filters/CompanderConfig.h"
#include "filters/CompanderFilter.h"
#include "filters/LiveprogFilter.h"
static void companderTiming(const fs::path &path)
{
    using namespace std;
    constexpr unsigned count = 65536;
    for (unsigned mode = 0; mode < 4; ++mode)
    {
        ofstream(path) << "Compander: TFResolution=" << mode << " Granularity=2\n";
        for (unsigned rate : {48000u, 44100u, 96000u})
        {
            unsigned channels = rate == 44100 ? 6 : 2;
            vector<float> reference;
            for (unsigned block : {65536u, 128u, 256u, 480u, 512u, 0u})
            {
                FilterEngine engine;
                engine.initialize(float(rate), channels, channels, channels, 0, count, path.wstring());
                vector<float> input(count * channels), result(input.size());
                bool planar = block == 256 || block == 512 || !block;
                bool inplace = block == 128 || block == 512 || block == 65536;
                auto index = [&](unsigned i, unsigned c) { return planar ? c * count + i : i * channels + c; };
                for (unsigned c = 0; c < channels; ++c)
                    input[index(0, c)] = .25f;
                auto &out = inplace ? input : result;
                unsigned seed = 123;
                for (unsigned pos = 0; pos < count;)
                {
                    seed = seed * 1664525u + 1013904223u;
                    unsigned n = (min)(count - pos, block ? block : 1 + seed % 1051);
                    if (planar)
                    {
                        float *src[6], *dst[6];
                        for (unsigned c = 0; c < channels; ++c)
                        {
                            src[c] = &input[index(pos, c)];
                            dst[c] = &out[index(pos, c)];
                        }
                        engine.process(inplace ? src : dst, src, n);
                    }
                    else
                        engine.process(&out[index(pos, 0)], &input[index(pos, 0)], n);
                    pos += n;
                }
                if (reference.empty())
                {
                    for (unsigned i = 0; i < count; ++i)
                        reference.push_back(abs(out[index(i, 0)]));
                    auto peak = max_element(reference.begin(), reference.end());
                    fprintf(stderr, "mode %u rate %u peak %td amplitude %g latency %u\n",
                            mode, rate, peak - reference.begin(), *peak, engine.getAlgorithmicLatency());
                    check(*peak > .01 && peak - reference.begin() == engine.getAlgorithmicLatency(), "impulse latency");
                    check(count_if(reference.begin(), reference.end(), [&](float x) { return x > *peak * .9f; }) == 1,
                          "duplicate pulse");
                    check(mode == 3 || reference[0] == 0, "undelayed pulse");
                    reference = out;
                }
                for (unsigned i = 0; i < count; ++i)
                    for (unsigned c = 0; c < channels; ++c)
                        check(abs(out[index(i, c)] - reference[i * channels + c]) <= 1e-6, "block dependence");
            }
        }
    }
    for (unsigned mode : {0u, 1u, 2u})
    {
        auto config = "Compander: TFResolution=" + to_string(mode) + " TimeConstant=";
        ofstream(path) << config << "0.22\n";
        FilterEngine engine;
        engine.initialize(48000, 2, 2, 2, 3, 480, path.wstring());
        auto feed = [&](bool settled) {
            for (int i = 0; i < 24; ++i)
            {
                float data[960];
                fill_n(data, 960, .25f);
                engine.process(data, data, 480);
                if (settled)
                    for (float sample : data)
                        check(abs(sample - .25f) < 1e-4, "compander reload gap or spike");
            }
        };
        feed(false);
        ofstream(path, ios::app) << "  # Preamp: -6 dB\n";
        check(!engine.loadConfig() && engine.getReloadCount() == 1, "comment reset DSP");
        feed(true);
        ofstream(path) << config << "0.5\n";
        check(engine.loadConfig(), "parameter change ignored");
        feed(true);
    }
    for (unsigned mode = 0; mode < 4; ++mode)
    {
        CompanderConfig cfg(L"TFResolution=" + to_wstring(mode) + L" Granularity=2");
        CompanderFilter direct(cfg);
        constexpr unsigned n = 16384;
        direct.initialize(48000, n, {L"L", L"R"});
        vector<float> l(n, .25f), r(n, .25f);
        l[10] = NAN;
        l[20] = INFINITY;
        l[30] = -INFINITY;
        float *planes[] = {l.data(), r.data()};
        direct.process(planes, planes, n);
        for (unsigned i = 0; i < n; ++i)
            check(isfinite(l[i]) && isfinite(r[i]), "compander upstream non-finite");
        for (unsigned i = n - 256; i < n; ++i)
            check(abs(l[i]) > .01f && abs(l[i] - r[i]) < .001f, "compander upstream recovery");
    }
    ofstream(path) << "Delay: 20 ms\n";
    FilterEngine delay;
    delay.initialize(48000, 2, 2, 2, 3, frames, path.wstring());
    check(!delay.getAlgorithmicLatency(), "intentional delay reported");
}

static void jamesTests(const fs::path &dir)
{
    using namespace std;
    fs::create_directory(dir);
    fs::copy(fs::path(__FILE__).parent_path().parent_path() / "examples/liveprog", dir,
             fs::copy_options::overwrite_existing);
    auto run = [&](string config, bool capture = false, unsigned channels = 2, float right = -1.f,
                   unsigned rate = 48000, bool antiPhase = false) {
        ofstream(dir / (capture ? "capture_config.txt" : "playback_config.txt")) << config << "\n";
        FilterEngine engine;
        engine.setDeviceInfo(capture, true, L"Test", L"", L"", L"");
        engine.initialize(rate, channels, channels, channels, channels == 2 ? 3 : 4, 256, dir.wstring());
        vector<float> data(24000 * channels);
        for (unsigned i = 0; i < 24000; i++)
        {
            if (antiPhase)
            {
                double wave = sin(i * .13);
                data[i * 2] = float(.2 * wave);
                data[i * 2 + 1] = float(-.19 * wave);
                continue;
            }
            data[i * channels] =
                float(.1 * cos(i * .13) * (config.find("Compander") != string::npos && i < 15000 ? .001 : 1.));
            if (channels == 2)
                data[i * 2 + 1] = right * data[i * 2];
        }
        for (unsigned i = 0; i < 24000; i += 375)
        {
            auto p = data.data() + i * channels;
            engine.process(p, p, 375);
        }
        for (float v : data)
            check(isfinite(v), "finite JamesDSP output");
        return data;
    };
    {
        // Exercise the filter directly so engine chunking cannot mask an overrun.
        LiveprogConfig options(L"");
        options.file = (dir / "direct.eel").wstring();
        ofstream(dir / "direct.eel")
            << "desc: Test\nmode:0<0,1,1>{Normal,Swap}Routing\n@init\nx=mode;\n@sample\nt=spl0; spl0=spl1*x; spl1=t;\n";
        options.params = L"mode=1";
        options.read();
        check(options.parameters.size() == 1 && options.parameters[0].options == L"{Normal,Swap}" &&
                  options.description == L"Test",
              "metadata");
        LiveprogFilter direct(options);
        direct.initialize(48000, 7, {L"L", L"R", L"RL", L"RR", L"C"});
        float samples[5][31];
        float *planes[5];
        for (int i = 0; i < 5; i++)
        {
            planes[i] = samples[i];
            std::fill_n(planes[i], 31, float(i + 1));
        }
        direct.process(planes, planes, 31);
        for (int i = 0; i < 5; i++)
            for (float v : samples[i])
                check(v == float(i == 4 ? 5 : (i ^ 1) + 1), "in-place pairs");
        ofstream(dir / "direct.eel") << "@init\nx=0;\n@sample\nsleep(1);spl0=0;\n";
        direct.initialize(48000, 7, {L"L"});
        check(!direct.error.empty(), "blocking VM extension");
    }
    for (auto header : {"", "@init // init\n"})
    {
        ofstream(dir / "minimal.eel") << header << " @sample  // samples\nspl0 *= .5;\n";
        check(abs(run("Liveprog: minimal.eel")[0] - .05) < 1e-6, "minimal EEL");
    }
    ofstream(dir / "sample_first.eel")
        << "gain_db:0<-24,24,0.5>Gain\n@sample\nspl0 *= scale;\n@init\nscale = 10^(gain_db/20);\n";
    check(abs(run(R"(Liveprog: File=sample_first.eel Params="gain_db=-6")")[0] - .0501187) < 1e-5,
          "sample before init with gain override");
    for (auto text : {L"File=\"room ir.wav\"   ", L"\"room ir.wav\" \r\n"})
        check(ConvolutionConfig::parse(text).path == L"room ir.wav", "quoted IR");
    fs::create_directories(dir / "sub dir");
    fs::copy_file(dir / "gain_balance.eel", dir / "sub dir/gain balance.eel", fs::copy_options::overwrite_existing);
    check(abs(run(R"(Liveprog: File=sub dir\gain balance.eel Params="gain_db=-6")")[0] - .0501187) < 1e-5,
          "unquoted EEL path");
    check(LiveprogConfig(L"File=sub dir\\gain balance.eel").file == L"sub dir\\gain balance.eel", "path without params");
    LiveprogConfig loopConfig(L"");
    loopConfig.file = (dir / "loop.eel").wstring();
    const char *nested = "while(1) (while(1) (x += 1;););";
    for (auto body : {"while(1) (x += 1;);", "loop(1000000000, x += 1;);", nested})
    {
        ofstream(dir / "loop.eel") << "@init\nx=0;\n" << body << "\n@sample\nspl0=x;\n";
        LiveprogFilter init(loopConfig);
        init.initialize(48000, 1, {L"L"});
        float v = 1;
        float *mono[] = {&v};
        init.process(mono, mono, 1);
        if (body == nested)
            check(init.error == checkErrorCode(-4) && v == 1, "nested init budget");
        else
            check(init.error.empty() && v == 65536, "bounded init loop");

        for (unsigned n : {1u, 128u, 480u})
            for (unsigned channels : {2u, 6u})
            {
                // Only the last pair runs away. A negative probe exposes the VM entry count.
                ofstream(dir / "loop.eel") << "@init\ncalls=0;\n@sample\ncalls+=1;\n"
                    << "(spl0>0) ? (" << body << ");\nspl0=calls;spl1=0;\n";
                struct Probe : LiveprogFilter
                {
                    using LiveprogFilter::LiveprogFilter;
                    float nextCount()
                    {
                        auto &p = *pairs.back();
                        p.data[0] = -1;
                        LiveProgProcess(p.state, 1);
                        return p.data[0];
                    }
                } filter(loopConfig);
                vector<wstring> names(channels);
                filter.initialize(48000, n, names);
                check(filter.error.empty() && !filter.getInPlace(), "sample budget setup");
                vector<float> input(channels*n, -.25f), output(input.size());
                fill_n(input.end()-2*n, 2*n, .25f);
                float *src[6], *dst[6];
                for (unsigned c=0; c<channels; ++c)
                {
                    src[c] = input.data()+c*n;
                    dst[c] = output.data()+c*n;
                }
                float count = 0;
                for (int pass=0; pass<2; ++pass)
                {
                    filter.process(dst, src, n);
                    check(output == input, "whole block dry bypass");
                    float next = filter.nextCount();
                    check(pass ? next == count+1 : next > 1, "faulted script ran again");
                    count = next;
                    fill(output.begin(), output.end(), 0.f);
                }
                ofstream(dir / "loop.eel") << "@sample\nspl0*=.5;\n";
                LiveprogFilter fixed(loopConfig);
                fixed.initialize(48000, n, names);
                fixed.process(dst, src, n);
                check(dst[channels-2][0] == .125f, "fixed script reload");
            }
    }
    {
        // The same finite workload fits one pair but exceeds a shared six-channel budget.
        ofstream(dir / "loop.eel") << "@sample\nloop(160,x+=1;);spl0*=.5;\n";
        for (unsigned channels : {2u, 6u})
        {
            LiveprogFilter filter(loopConfig);
            filter.initialize(48000, 128, vector<wstring>(channels));
            float input[128], output[6][128], *src[6], *dst[6];
            fill_n(input, 128, .5f);
            for (unsigned c = 0; c < channels; ++c)
            {
                src[c] = input;
                dst[c] = output[c];
            }
            filter.process(dst, src, 128);
            check(output[0][0] == (channels == 2 ? .25f : .5f), "shared pair budget");
        }
    }
    {
        char shortCode[] = "@init\n@sample";
        float scratch[6] = {};
        auto state = jamesCreate(48000, 1, scratch);
        LiveProgConstructor(state);
        LiveProgStringParser(state, shortCode);
        LiveProgDestructor(state);
        free(state);
    }
    {
        ofstream(dir / "playback_config.txt") << "Convolution:\n";
        FilterEngine watch;
        watch.initialize(48000, 2, 2, 2, 3, 256, dir.wstring());
        ofstream(dir / "capture_config.txt") << "Preamp: -3 dB\n";
        check(!watch.hasWatchedFilesChanged(), "empty convolution isolation");
    }
    for (bool bypass : {false, true})
    {
        ofstream(dir / "playback_config.txt") << "SoundstageWideness: Level=75\n";
        FilterEngine engine;
        engine.setPassThrough(bypass);
        engine.initialize(48000, 6, 6, 6, 63, 256, dir.wstring());
        vector<float> input(6 * 4096), output(input.size());
        for (size_t i = 0; i < input.size(); ++i) input[i] = float(.2 * sin(i * .31));
        engine.process(output.data(), input.data(), 4096);
        bool widened = false;
        for (size_t i = 0; i < input.size(); i += 6)
        {
            check(!memcmp(&input[i + 2], &output[i + 2], 2 * sizeof(float)), "center and LFE");
            widened |= input[i] != output[i] || input[i+1] != output[i+1];
        }
        check(bypass ? input == output : widened, "role bypass and surround width");
    }
    auto dry = run("Preamp: 0 dB");
    string gainLine = "Liveprog: File=\"gain_balance.eel\" Params=\"gain_db=-6;balance=";
    auto data = run(gainLine + "0\"");
    check(abs(data[0] - .0501187) < 1e-6 && abs(data[1] + .0501187) < 1e-6, "EEL gain");
    check(run(gainLine + "-1\"")[1] == 0 && run(gainLine + "1\"")[0] == 0, "balance");
    check(abs(run(gainLine + "0\"", true, 1)[0] - .0501187) < 1e-6, "mono gain");
    check(abs(run("Liveprog: soft_clipper.eel")[0] - tanh(.14125375)) < 1e-5, "clip");
    check(run("Liveprog: File=mid_side_shaper.eel Params=\"side_db=-6\"") == data, "mid side");
    ifstream source(dir / "gain_balance.eel");
    ofstream crlf(dir / "copy file.eel", ios::binary);
    string line;
    while (getline(source, line))
        crlf << line << "\r\n";
    crlf.close();
    check(run("Liveprog: File=\"copy file.eel\" Params=\"gain_db=-6\"") == data, "CRLF");
    ofstream(dir / "bad.eel") << "@init\nx=1;\n@sample\nspl0 = (;\n";
    check(run("Liveprog: bad.eel") == dry, "syntax bypass");
    check(run("Liveprog: absent.eel") == dry, "missing bypass");
    ofstream(dir / "bad.eel") << "@init\nx=0;\n@sample\nspl0=x/x; spl1=1/x;\n";
    auto invalid = run("Liveprog: bad.eel");
    check(invalid[0] == 0 && invalid[1] == 0, "finite guard");
    auto energy = [](const vector<float> &v) {
        double sum = 0;
        for (size_t i = v.size() / 2; i < v.size(); i++)
            sum += v[i] * v[i];
        return sum;
    };
    string width = "SoundstageWideness: Level=";
    double narrow = energy(run(width + "30")), neutral = energy(run(width + "50")), wide = energy(run(width + "75"));
    check(narrow > 0 && narrow < neutral && neutral < wide && abs(neutral / energy(dry) - 1) < .1, "width");
    for (int level : {30, 75})
    {
        string endpoint = width + to_string(level);
        for (float right : {0.f, 1.f})
        {
            auto clamped = run(width + (level == 30 ? "0" : "100"), false, 2, right);
            check(clamped == run(endpoint, false, 2, right) && energy(clamped) > 0, "width clamp");
        }
        auto antiPhase = run(endpoint, false, 2, -.95f, 48000, true);
        for (float sample : antiPhase)
            check(abs(sample) < 1.f, "bounded anti-phase width");
    }
    check(run(width + "75", true) == dry, "capture width");
    auto center = run(width + "75", false, 2, 1);
    for (size_t i = 0; i < center.size(); i += 2)
        check(abs(center[i] - center[i + 1]) < 1e-5, "center");
    string comp = "Compander: Granularity=2";
    CompanderConfig config(
        L"tIMeConstant=.3 Granularity=9 TFResolution=-1 Points=\"400:1;200:0;95:-1;800:0;1600:0;3400:0;7500:0\"");
    check(config.time == .3 && config.granularity == 4 && config.resolution == 0 && config.gain[0] == -1 &&
              CompanderConfig(config.serialize()).serialize() == config.serialize(),
          "compander config");
    for (int r = 1; r <= 3; r++)
        check(energy(run(comp + " TFResolution=" + to_string(r))) > 0, "TF resolution");
    string points = " Points=\"95:1.0;200:1.0;400:1.0;800:1.0;1600:1.0;3400:1.0;7500:1.0\"";
    check(energy(run(comp + " TFResolution=3" + points, true, 2, -1.f, 16000)) > 0, "16 kHz Gammatone");
    vector<vector<float>> granularities;
    for (int g = 0; g <= 4; ++g)
    {
        auto response = run("Compander: TFResolution=3 Granularity=" + to_string(g) + points);
        check(find(granularities.begin(), granularities.end(), response) == granularities.end(),
              "distinct gammatone rates");
        granularities.push_back(std::move(response));
    }
    auto flat = energy(run(comp));
    auto boost = energy(run(comp + points));
    fprintf(stderr, "comp %g %g\n", flat, boost);
    check(flat > 0 && boost > flat * 1.1 && energy(run(comp, true, 1)) > 0, "compander");
    vector<float> ir(128);
    ir[0] = ir[3] = .8f;
    ir[5] = ir[6] = .1f;
    writeIR(dir / "four.wav", 4, 48000, ir);
    string chain = "Convolution: Mode=TrueStereo File=four.wav\n" + comp + "\n" + gainLine + "0\"\n" + width + "75";
    for (unsigned rate : {44100, 48000, 96000, 192000})
        for (unsigned channels : {1, 2, 6, 8})
            for (bool capture : {false, true})
            {
                auto path = dir / (capture ? "capture_config.txt" : "playback_config.txt");
                ofstream(path) << chain << "\n";
                FilterEngine engine;
                engine.setDeviceInfo(capture, true, L"Test", L"", L"", L"");
                engine.initialize(float(rate), channels, channels, channels, 0, 65536, path.wstring());
                vector<float> impulse(65536 * channels);
                fill_n(impulse.begin(), channels, 1.f);
                engine.process(impulse.data(), impulse.data(), 0);
                engine.process(impulse.data(), impulse.data(), 65536);
                for (float value : impulse) check(isfinite(value), "analysis finite");
                check(any_of(impulse.begin(), impulse.end(), [](float v) { return abs(v) > 1e-5f; }), "analysis signal");
            }
    ofstream(dir / "capture_config.txt") << comp << "\n";
    auto output = run(chain);
    check(energy(output) > 0 && output == run(chain), "chain");
    FilterEngine p, c;
    init(p, dir, false, true);
    init(c, dir, true, true);
    ofstream(dir / "gain_balance.eel", ios::app) << "\n// changed\n";
    for (int i = 0; i < 500 && !p.getReloadCount(); i++)
        Sleep(10);
    check(p.getReloadCount() == 1 && !c.getReloadCount(), "script watch");
}
