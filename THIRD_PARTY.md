# Components and acknowledgments

The instrument, its voicing and its editor use the [hdslave Plug-in License](LICENSE.txt) where applicable. The following components retain their own terms. Each platform package includes the applicable notices outside the plug-in binary or bundle.

| Component | Use and notices |
| --- | --- |
| [CLAP](https://github.com/free-audio/clap) | Alexandre Bique and contributors. The instrument uses 1.2.9 headers. The desktop adapter uses 1.2.10 headers. [MIT](licenses/MIT-clap.txt) |
| [SP-16 screen interface](https://github.com/PimpMySP16/sp16plugins) | hdslave and sp16plugins contributors. Screen v1 and v2 headers. [MIT](licenses/MIT-sixteen.txt) |
| Melodee screen interfaces | Kerem Kilic (Ellic Studio). Sample and Melodee screen ABI declarations in src. [MIT](licenses/MIT-melodee-screen.txt) |
| [Inter](https://github.com/rsms/inter) | The Inter Project Authors. Rasterized lettering in src/ui/lettering.h. [SIL Open Font License](licenses/OFL-inter.txt) |
| [Departure Mono](https://departuremono.com/) | Helena Zhang. Rasterized glyphs in src/ui/font.h. [SIL Open Font License](licenses/OFL-departure-mono.txt) |
| [clap-wrapper](https://github.com/free-audio/clap-wrapper) | defiantnerd and contributors. VST3 bridge, including local build-time adaptations described in cmake/VST3.cmake. [MIT](licenses/MIT-clap-wrapper.txt). Includes [fmt](licenses/MIT-fmt.txt) by Victor Zverovich and contributors and a public-domain PreSonus gain-reduction header. |
| [VST 3 SDK](https://github.com/steinbergmedia/vst3sdk) | Steinberg Media Technologies GmbH. [MIT](licenses/MIT-vst3-sdk.txt) |
| GCC runtime | Linux hardware builds and MinGW-w64 builds use GCC runtime libraries under [GPLv3](licenses/GPL-3.0.txt) with the [runtime exception](licenses/GCC-runtime-exception.txt). |

Windows packages additionally include MinGW-w64 14.0.0 [project](licenses/windows/MinGW-w64.txt) and [runtime](licenses/windows/MinGW-w64-runtime.txt) notices, including ZPL 2.1 and component terms, and [winpthreads](licenses/windows/winpthreads-COPYING.txt). The macOS and Windows VST3 builds fetch pinned dependencies into the build directory. See the source tree for the exact revisions and adapter changes.

The reference instrument and software format names belong to their respective owners. This is an independent implementation. The [README](README.md) identifies the published operating information, patch settings and isolated note used for comparison. No sample, instrument ROM, firmware, preset bank or external synthesis library is embedded in the voice.
