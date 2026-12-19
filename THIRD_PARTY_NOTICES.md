# Third-party notices

Equalizer APO RE changes are licensed under [GNU GPL version 3](LICENSE).
The original copyright and license notices remain with the respective sources.

## Source snapshots

| Component | Authors and source | Version | License |
| --- | --- | --- | --- |
| Equalizer APO | Jonas Thedering, [Equalizer APO repository](https://git.code.sf.net/p/equalizerapo/code) | 1.4.2, `ca41d38cd09fe3cd9f29e40df51bbe408df65822` | [GPL-2.0-or-later](License.txt) |
| JamesDSP | James Fung ([james34602](https://github.com/james34602/JamesDSPManager)), via [Audio4Linux/JDSP4Linux](https://github.com/Audio4Linux/JDSP4Linux/tree/3b92457078f4b3943393b392d9f321dfda2424f8) | Core from the linked snapshot, `3b92457078f4` | JDSP4Linux is GPLv3. See the core notice below. |
| Portable EEL2 | Nullsoft NS-EEL, [Cockos WDL](https://github.com/justinfrankel/WDL), [James Fung](https://github.com/james34602/EEL_CLI) | Included in the JamesDSP snapshot | zlib-style NS-EEL terms and individual file notices |
| muparserx | Ingo Berg, [beltoforion/muparserx](https://github.com/beltoforion/muparserx/tree/06b928eedaaf0306b8dc010573436d4e62fa4875) | 3.0.1 with local changes | [BSD-2-Clause](third_party/muparserx/License.txt) |
| libHybridConv | Christian Borss, [Equalizer APO source tree](https://sourceforge.net/p/equalizerapo/code/ci/1.4.2/tree/libHybridConv-0.1.1/) | 0.1.1 | GPL-2.0-or-later in headers, GNU Library GPL-2.0-or-later in implementation files |

**JamesDSP core.** The [JDSP4Linux license](https://github.com/Audio4Linux/JDSP4Linux/blob/3b92457078f4b3943393b392d9f321dfda2424f8/LICENSE)
covers the host project. The bundled core carries a [GPLv2 text](third_party/jamesdsp/LICENSE).
Whether the core permits use under a later GPL version needs confirmation before distribution.

## Build and runtime dependencies

Qt versions may vary by build. The other versions below follow the [vcpkg manifest](vcpkg.json) baseline.

| Component | Project or authors | Version | License |
| --- | --- | --- | --- |
| Qt | The Qt Company and contributors, [Qt 6](https://code.qt.io/cgit/qt/qt5.git/) | 6.8.3 in CI | LGPL-3.0 for the Qt libraries used here |
| FFTW | Matteo Frigo and Steven G. Johnson, [FFTW3](https://github.com/FFTW/fftw3) | 3.3.11 | GPL-2.0-or-later |
| libsndfile | Erik de Castro Lopo and contributors, [libsndfile](https://github.com/libsndfile/libsndfile) | 1.2.2 | LGPL-2.1-or-later |
| TCLAP | Michael E. Smoot, Daniel Aarno and contributors, [TCLAP](https://gitlab.com/tclap/tclap) | 1.2.5 | MIT |
| FLAC, Ogg, Vorbis | Xiph.Org, [FLAC](https://github.com/xiph/flac), [Ogg](https://github.com/xiph/ogg), [Vorbis](https://github.com/xiph/vorbis) | 1.5.0, 1.3.6, 1.3.7 | BSD-3-Clause library terms |
| Opus | [Xiph.Org and contributors](https://github.com/xiph/opus) | 1.5.2 | BSD-3-Clause and accompanying notices |
| LAME | [LAME Project](https://sourceforge.net/p/lame/svn/) | 3.100 | LGPL, see package notice |
| mpg123 | [mpg123 Project](https://sourceforge.net/p/mpg123/code/) | 1.33.4 | LGPL-2.1, see package notice |

Binary packages include notices for JamesDSP, muparserx and the listed vcpkg dependencies in `licenses/`.
Microsoft Visual C++ runtime files are redistributed under Microsoft's Visual Studio terms.
