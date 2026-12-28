CXX ?= g++
ARM := arm-linux-gnueabi-g++
FLAGS := -std=c++17 -Wall -Wextra -Werror -Ithird_party/clap/include -Ithird_party -Isrc
OPT := -O3 -ffp-contract=fast -fno-math-errno -fno-trapping-math -fno-rtti -fno-exceptions -fvisibility=hidden -fPIC
A9 := -march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp
LINK := -shared -s -static-libgcc -static-libstdc++ -Wl,--gc-sections,-z,now,-O1,--version-script=src/exports.map
SRC := src/latenightfm.cpp $(wildcard src/*.h src/ui/*.h) src/exports.map Makefile
QEMU := qemu-arm -cpu cortex-a9 -L /opt/sp16/sysroot
.PHONY: all sp16 sp16-test test sanitize bench sp16-render render fingerprint-update sp16-fingerprint-update
all: build/LateNightFM.clap
sp16: build/LateNightFM-sp16.clap
	sp16-check-glibc $<
build/LateNightFM-sp16.clap: $(SRC)
	@mkdir -p build
	$(ARM) $(FLAGS) $(OPT) $(A9) -DSP16 $< $(LINK) -o $@
build/LateNightFM.clap: $(SRC)
	@mkdir -p build
	$(CXX) $(FLAGS) $(OPT) -mcpu=cortex-a55 -DMPC $< $(LINK) -o $@
build/host-arm: tests/host.cpp $(wildcard tests/*.h) $(SRC)
	@mkdir -p build
	$(ARM) $(FLAGS) -O2 $(A9) -DSP16 $< -static-libgcc -static-libstdc++ -ldl -o $@
build/host: tests/host.cpp $(wildcard tests/*.h) $(SRC)
	@mkdir -p build
	$(CXX) $(FLAGS) -O2 -DMPC $< -ldl -o $@
sp16-render: sp16 build/host-arm
	$(QEMU) build/host-arm build/LateNightFM-sp16.clap build/arm
render: all build/host
	build/host build/LateNightFM.clap build/mpc
sp16-test: sp16-render
	cmp tests/fingerprint-sp16.txt build/arm.txt
test: render
	cmp tests/fingerprint.txt build/mpc.txt
sp16-fingerprint-update: sp16-render
	cp build/arm.txt tests/fingerprint-sp16.txt
fingerprint-update: render
	cp build/mpc.txt tests/fingerprint.txt
bench: all build/host
	tools/bench.sh --inside
SAN := -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g
sanitize:
	@mkdir -p build
	$(CXX) $(FLAGS) $(SAN) -fPIC -shared -DMPC src/latenightfm.cpp -o build/san.clap
	$(CXX) $(FLAGS) $(SAN) -DMPC tests/host.cpp -ldl -o build/san
	build/san build/san.clap build/san
