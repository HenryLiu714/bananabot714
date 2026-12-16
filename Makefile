# make dev      native Mac build with debug info and sanitizers, for day-to-day work
# make release  the upload: static Linux x86-64 binary at build/bot
# make test     unit tests, native, with sanitizers
# make native   optimized Mac build at build/bot-native, for bench and self-play
# make bench    native, then a fixed-depth search of fixed positions: node count and speed
# make save NAME=x   keep the current native build as builds/x, to play later versions against
# make check    release, then the guide's file-type and 1 MiB size checks
# make sandbox  release, then the upload check's UCI conversation in the server's Docker sandbox

SRCS     := $(wildcard src/*.cpp)
HEADERS  := $(wildcard src/*.h)
LIB_SRCS := $(filter-out src/main.cpp,$(SRCS))
TEST_SRCS := $(wildcard tests/*.cpp)
CXXFLAGS := -std=c++20 -Wall -Wextra
MAX_BYTES := 1048576

.PHONY: dev release native bench save test check sandbox clean

dev: build/bot-dev
build/bot-dev: $(SRCS) $(HEADERS) | build
	clang++ $(CXXFLAGS) -O1 -g -fsanitize=address,undefined -o $@ $(SRCS)

native: build/bot-native
build/bot-native: $(SRCS) $(HEADERS) | build
	clang++ $(CXXFLAGS) -O2 -o $@ $(SRCS)

bench: build/bot-native
	./build/bot-native bench

save: build/bot-native
	@[ -n "$(NAME)" ] || { echo "usage: make save NAME=<name>"; exit 1; }
	@[ ! -e builds/$(NAME) ] || { echo "builds/$(NAME) already exists"; exit 1; }
	mkdir -p builds
	cp build/bot-native builds/$(NAME)

release: build/bot
build/bot: $(SRCS) $(HEADERS) | build
	zig c++ -target x86_64-linux-musl $(CXXFLAGS) -O2 -static -s \
		-ffunction-sections -fdata-sections -Wl,--gc-sections -o $@ $(SRCS)

test: build/tests
	./build/tests
build/tests: $(LIB_SRCS) $(TEST_SRCS) $(HEADERS) | build
	clang++ $(CXXFLAGS) -O1 -g -fsanitize=address,undefined -o $@ $(LIB_SRCS) $(TEST_SRCS)

check: build/bot
	@file build/bot
	@file build/bot | grep -Eq 'x86-64.*(statically linked|static-pie linked)' \
		|| { echo "FAIL: not a static Linux x86-64 binary"; exit 1; }
	@size=$$(stat -f %z build/bot); echo "size: $$size / $(MAX_BYTES) bytes"; \
		[ $$size -le $(MAX_BYTES) ] || { echo "FAIL: over 1 MiB"; exit 1; }

sandbox: check
	printf 'FROM scratch\nCOPY bot /engine\n' | docker build -q --platform linux/amd64 -t bananabot-test -f - build
	(printf 'uci\nisready\nposition startpos\ngo wtime 60000 btime 60000 winc 0 binc 0\n'; sleep 10; printf 'quit\n') \
	| docker run -i --rm --pull never --network none --read-only --cpus 1 --cpu-shares 4096 \
		--memory 128m --memory-swap 128m --pids-limit 64 --user 65534:65534 --cap-drop ALL \
		--security-opt no-new-privileges --tmpfs /tmp:size=16m,noexec --log-driver none \
		--platform linux/amd64 bananabot-test /engine; echo "exit code $$?"

build:
	mkdir -p build

clean:
	rm -rf build
