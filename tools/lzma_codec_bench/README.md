This isolated benchmark measures only the native LZMA1 codec's optimization.
It never configures an editor build, populates dependencies, changes a reference
image/profile or contacts a service. It compiles the unchanged production
`src/object_storage_compression.cpp` once in Debug and links it with two copies
of the existing four 7z C sources: `-g -O0` and `-g -O2`, both `Z7_ST`. The
optimized side loads the actual repository codec CMake fragment with dependency
lookup restricted to supplied paths. It rejects transitive codec optimization
options on consumers.

The input is extracted from the actual frozen Windows E0 component. Native
canonical re-encoding and byte comparisons against its original application and
bitmap helper verify that this is precisely the published executable bundle.
The production properties remain level9, fb273, one thread, reduceSize=input
size, five property bytes and the existing end marker. No checksum or signature
is added. Each result must equal the complete Windows LZMA stream byte-for-byte
and expand back to the input, or the helper exits nonzero.

Measured on the local WSL host, 2026-12-10, one sequential run per variant:

| Debug compiler | Codec `-O0` | Codec `-O2` | Ratio |
| --- | ---: | ---: | ---: |
| Clang 18.1.3 | 32.9972s | 24.2821s | 1.36x |
| GCC 13.3.0 | 31.7570s | 16.9556s | 1.87x |

Every run used 30,001,672 identical input bytes (Windows E0 application
25,080,832 bytes plus helper4,920,832 bytes and native framing), producing
3,463,966 identical LZMA bytes. These single local trials do not reproduce or
explain a fourteen-minute cloud run. The full isolated pack below peaked at
432,560 KiB RSS; cloud CPU/memory pressure was not measured here.

The existing Debug flags on the real Linux `apptraverse_lzma1` target were only
`-g` (plus PIC in the standalone console build). The correct optimization
boundary is PRIVATE compile options on that external C codec target, rather
than global Debug flags or a Release application build. The scoped change in
`cmake/apptraverse_storage_codecs.cmake` adds only Debug `-O2` for GNU/Clang/AppleClang.
It retains symbols, leaves application/model flags and assertions untouched,
and does not change the MSVC Debug policy (`/RTC1` conflicts with `/O2`).
Only Linux Clang/GCC were executed. No existing editor build was reconfigured or
rebuilt. The target-only source change takes effect at its owner's next build;
all validation here uses the isolated helper directory.

Reproduce with existing dependency source directories (no CPM/network needed):

```sh
SOURCE=/path/to/AppTraverse
BENCH=/tmp/editor-lzma-bench
cmake -S "$SOURCE/tools/lzma_codec_bench" -B "$BENCH" -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DLZMA_C_SOURCE_DIR=/existing/7zip/C \
  -DMISC_CPP_INCLUDE_DIR=/existing/aether-miscpp/src \
  -DLZ4_INCLUDE_DIR=/existing/lz4/lib
cmake --build "$BENCH" -j4
FIXTURE=/immutable/apps/app-shared-editor
"$BENCH/lzma_bench_o2" "$FIXTURE/executables/windows-x64/E0.ats" \
  "$FIXTURE/images/R0/windows-x64/shared_editor.exe" \
  "$FIXTURE/images/R0/windows-x64/shared_editor_bitmap_cache.exe" "$BENCH/o2.lzma"
"$BENCH/lzma_bench_o0" "$FIXTURE/executables/windows-x64/E0.ats" \
  "$FIXTURE/images/R0/windows-x64/shared_editor.exe" \
  "$FIXTURE/images/R0/windows-x64/shared_editor_bitmap_cache.exe" "$BENCH/o0.lzma"
cmp "$BENCH/o0.lzma" "$BENCH/o2.lzma"
```

An existing packer can also be relinked without changing any application source,
object, library or build setting. `relink_packer.py` reads Ninja's existing linker
command, replaces exactly the LZMA1 archive, and requires a new output outside
that build directory. It executes the compiler directly, not a shell command.

```sh
python3 "$SOURCE/tools/lzma_codec_bench/relink_packer.py" \
  --build-dir /existing/editor-build --codec-archive "$BENCH/liblzma_o2.a" \
  --output "$BENCH/shared_editor_pack_fast"
```

Actual local result: `/home/nickc/editor-lzma-bench-20261210/shared_editor_pack_fast`
was relinked from `/home/nickc/shared-editor-build` with only the Clang `-O2`
codec archive substituted. A complete isolated R0 pack took **20.86s elapsed**
(20.16s user,0.36s system), and its entire `E0.ats` compared equal to the frozen
Windows component using `cmp`. Output was under the benchmark directory; the
original editor build and immutable fixture remained unchanged. The new packer
is a local Debug executable; cloud execution/deployment was not performed.

Logs, native outputs and the standalone packer are under
`/home/nickc/editor-lzma-bench-20261210`; GCC comparison outputs are in the
adjacent `editor-lzma-bench-20261210-gcc` directory.
