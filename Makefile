.PHONY: all run clean

all:
	cmake -S . -B build
	cmake --build build

run: all
	./build/src/brick

clean:
	rm -rf build
