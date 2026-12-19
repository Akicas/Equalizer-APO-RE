"""Run after packaging. Requires numpy and soundfile."""
from pathlib import Path
import shutil
import subprocess
import numpy as np
import soundfile as sf

root = Path(__file__).resolve().parents[1]
work = root / ".work" / "chains"
work.mkdir(parents=True, exist_ok=True)
for script in (root / "dist/config/liveprog").glob("*.eel"):
    shutil.copy(script, work)
ir = np.random.default_rng(42).normal(size=(4096, 4)) * .001 * np.exp(-np.arange(4096)[:, None]/1000)
ir[0] = [.75, .05, .04, .75]
sf.write(work / "four.wav", ir, 48000, subtype="FLOAT")
comp = 'Compander: TimeConstant=0.22 Granularity=2 TFResolution=0 Points="95:-1;200:0;400:1;800:0;1600:-1;3400:0;7500:1"\n'
play = ('Preamp: -12 dB\nFilter: ON PK Fc 1000 Hz Gain -2 dB Q 1\n'
        'Convolution: Mode=TrueStereo Layout=LL_LR_RL_RR File=four.wav\n' + comp +
        'Liveprog: File=soft_clipper.eel\n')
mic = ('Preamp: -12 dB\nFilter: ON HP Fc 80 Hz Q 0.707\n' + comp +
       'Liveprog: File=gain_balance.eel Params="gain_db=-2;balance=0"\n')
for name, chain in [('playback', play), ('capture', mic), ('control', mic)]:
    role = 'playback' if name == 'playback' else 'capture'
    if name != 'control':
        chain += 'SoundstageWideness: Level=70\n'
    (work / (role + '_config.txt')).write_text(chain)
    subprocess.run([root / 'dist/Benchmark.exe', '--nopause', '-v', '--config-dir', work,
                    '-l', '10', '-r', '48000', '-o', name + '.wav'] +
                   (['--capture'] if role == 'capture' else []), cwd=work, check=True)
    samples, rate = sf.read(work / (name + '.wav'))
    assert rate == 48000 and samples.shape == (480000, 2)
    assert np.isfinite(samples).all() and 0 < abs(samples).max() < 32767/32768
    print(name, abs(samples).max())
    if name == 'capture':
        reference = samples
    if name == 'control':
        np.testing.assert_array_equal(reference, samples)
