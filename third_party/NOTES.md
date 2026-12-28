# Vendored headers

- clap/include and clap/LICENSE contain the CLAP 1.2.9 headers and their license. No local API changes.
- sixteen/screen.h and sixteen/screen-v1.h carry the SP-16 host interfaces. No local API changes.
- The two MPC screen headers live with the plug-in source. The font data is a raster subset of Departure Mono.

See THIRD_PARTY.md in the project root for credits and notices. The VST3 sources are build dependencies. All local adapter patches are in cmake/VST3.cmake and apply to build copies.
