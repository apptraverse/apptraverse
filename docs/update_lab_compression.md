# Choosing a compressor for UpdateLab

From 2026-11-23, the service compresses all supplied components **regular LZMA1** from the C SDK 7-Zip (26.06, `fb=273`, The file contains 5 bytes of parameters before the stream. When unpacked once, the SDK uses the output buffer as a dictionary. The previously measured increase in optimized PE for the LZMA1 decoder was **9.50 kibbe**, of them **9.34 kiB** it's machine code. The user-export application also contains an encoder. [7-Zip LZMA SDK](https://www.7-zip.org/sdk.html).

## LZMA1 delivery files

Dimensions include a 24-byte packet header and codec parameters. The LZMA1 column is taken from the disk after the usual publication of the Windows x64 Debug service. A string of 20,000 objects is collected by the same encoder through the same encoder `update_lab_pack full`. For the Zstd column, the same input bytes are recompressed libzstd 1.5.7 with the previous levels (9 for EXE, 19 for states), `windowLog=20`, magicless, checksum off.

| Component | No packaging, B | LZMA1, B | Zstd, B |
| --- | ---: | ---: | ---: |
| Full built-in R3 | 1 545 | 465 | 480 |
| Basic delta R2→R3 | 436 | 157 | 172 |
| Full Russian package R3 | 394 857 | 399 128 | 393 853 |
| Windows E1 | 11 298 304 | 1 343 279 | 1 910 289 |
| Native graph, 20,000 objects | 2 022 403 | 43 219 | 76 917 |

The 384 KB Russian test package has pseudo-random content created specifically for monitoring the docking. At this input, LZMA1 has increased the size. At this input, EXE has to be reduced by unpacking time. At the same Windows host, the median of nine E1 decompressions from memory through Python/liblzma was 135.7 ms, through python-zstandard - 17.4 ms. These are individual measurements of Python libraries. The numbers for each file are stored in the same Windows host `artifacts/update-lab/lzma1-packet-comparison.json`.

## Historical comparison of codecs

Initial delivery used Zstd 19 for native states and Zstd 9 for EXE with a window of up to 1 MiB. The tables below retain the terms of the original experiment. Zstd's measurements before switching to magicless included four-byte magic `ATSTATE1`.

## Methods

Measurements made on this Windows x64 host, Intel Family 6 Model 154, Python
3.11.9, python-zstandard 0.25.0 with libzstd 1.5.7, Brotli 1.2.0 Script:
`tools/benchmark_update_compression.py`. For each codec, the median is three
memory is measured in individual processes as an increase in peak working set
The OS is relative to the process with the input already read
python binding/allocator buffers and behavior, not just algorithm memory.

Body: true complete native images with localizations R0 (1,034 B), R3 (1,461 B),
USER after version passes, rollbacks and transfers (2,805 B), and correct
a native graph of 20,000 TextObjects with origin,
with different names and texts in three languages (2,022,403 B)
`update_lab_pack corpus`: This is a scalable test set, not real
demonstration random payload of language packets
the state measurements are not included.

## The result on the graph of 20,000 objects

| Codec | Compressed size, B | Compression, ms | Unpacking, MS | Additional Peak Encoder, MiB | Extra pick decoder, MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Zstd 9, window 1 MiB | 89 941 | 28.59 | 1.855 | 10.39 | 2.00 |
| Zstd 15, window 1 MiB | 89 894 | 45.00 | 1.489 | 16.37 | 2.00 |
| **Zstd 19, window 1 MiB** | **76 897** | **1 260.95** | **1.864** | **16.91** | **2.00** |
| LZ4 HC 12 | 255 048 | 206.43 | 1.606 | 0.57 | 3.95 |
| LZMA2 preset 9, dictionary 1 MiB | 45 336 | 669.56 | 7.919 | 12.64 | 5.03 |
| LZMA2 preset 9, dictionary 8 MiB | 45 456 | 691.45 | 7.191 | 34.14 | 5.95 |
| Raw Deflate 9 | 140 053 | 162.88 | 3.131 | 0.57 | 3.90 |
| Bzip2 9 | 55 771 | 125.70 | 25.591 | 6.46 | 7.44 |
| Brotli 11, window 1 MiB | 86 553 | 2 980.85 | 3.505 | 21.20 | 5.12 |

Here, the Zstd 19 delivers 14.5% fewer bytes than the Zstd 9, at the cost of a long offline build.
LZMA2 with a small dictionary compresses better, but unpacks 4.25 times slower.
LZMA2 with 8 MiB vocabulary didn't improve the size of this corpus. Zstd 15 didn't improve much
the LZ4 required 3.32 times more bytes than the Zstd 19.
These are the results of a particular hull; small differences in speed between the fast ones
codecs should not be transferred to other devices.

Brotli 11 with the same window gave a larger file, a longer unpacking and a larger one
measured memory peak than Zstd 19 `lgwin=20` through
[official Python Coverper](https://github.com/google/brotli/blob/master/python/brotli.py).

On small real states, Zstd 19 gave 581 B for R0, 802 B for R3, and 586 B
this is the size of the standard frame in the original measurement; the former external
the header added 36 B. Now the metadata is 24 B, and the frame is shorter by 4 B.
Deltas further reduce the canonical input data to modified layers:
the compressor does not replace the calculation of a graph delta.
For example, R2→R3 occupies 155 B along with the header, the full R3 occupies 838 B.
On R0→R1, where the translation arrays of both languages change, the delta is almost equal to the full
image: 614 vs. 626 B for R1. Delta does not guarantee winning on tiny graphs.

## Size of decoder code

Separately measured Zstd 1.5.7, Windows x64, MSVC 19.44/v143: minimum C EXE,
provocative `ZSTD_decompress`, It's not the same EXE without a decoder
it's linked; the PDB and the size of the external CRT DLL are not included
including a small calling code and additional imports, rather than size `.lib`.

| Configuration of decoder probe | Machine code `.text`, KiB | Constants/lines `.rdata`, KiB | EXE gains on disk, KiB |
| --- | ---: | ---: | ---: |
| Existing UpdateLab Debug library without optimization | 132.78 | 28.59 | 170.50 |
| Separate assembly of the decoder by size, `/O1 /Ob1 /Gy /Gw`, linker `/OPT:REF /OPT:ICF` | 58.61 | 4.37 | 64.00 |

Section sizes are taken from PE VirtualSize, file size is the actual difference
eXE also includes unwind metadata and file alignment
ASM and legacy frames disabled. Debug uses an already assembled library
example `/MDd`; size probe uses `/MD`, `NDEBUG` and only common/decompress
both probes successfully unpacked the built-in frame
the size of a C-decoder, not the release-assembly of the application and not the re-measurement of the speed.

Total benchmark for a separate optimized decoder Zstd - — **about 64 KiB in EXE**.
The original application also used a compressor for USER export and packaging
the reduced state; its complete addition Zstd is not described by this number.
Sources probe, link maps, PE parser and results are in
`artifacts/update-lab/code-footprint/`, numerical data — `results.json`.

## Supplement: Normal LZMA1

Measured individual C decoder `LzmaDec.c` from the official 7-Zip SDK 26.06,
commit `d3296e39e1f1f92c7b41c0c3848e65640428d42d`, without LZMA2, XZ, ASM,
the footprint technique is the same as for the Zstd above.

| Decoder | `.text`, KiB | `.rdata`, KiB | Growth EXE, KiB |
| --- | ---: | ---: | ---: |
| LZMA1 C, Debug | 22.22 | 0.21 | 23.00 |
| LZMA1 C, `/O1 /Ob1 /Gy /Gw`, `/OPT:REF /OPT:ICF` | 9.34 | 0.45 | 9.50 |

For `lc=3, lp=0, pb=2` allocator probe single-use `LzmaDecode` fixed
16,256 B in probability, structure `CLzmaDec` — - 128 B. This API uses
the entire pre-dedicated output buffer as a dictionary (`p.dic = dest`); separately
1 MiB history in this mode does not stand out. Output buffer, input,
stack and allocator overheads - individual costs. Streaming API requires
so the peak of Python/XZ can't be attributed to that
native C one-call decoder.
([Source SDK](https://github.com/ip7z/7zip/blob/26.06/C/LzmaDec.c))

Additional Python/liblzma run with raw LZMA1, preset 9, dictionary 1 MiB:
on the column 2 022 403 B the result is 45 285 B, compression 724.65 ms, unpacking 7.632 ms.
This is the liblzma binding speed, not the SDK C decoder speed. Native R0
R3 and USER gave 546, 756 and 568 B respectively. All four round-trips passed
raw stream does not have checksum: `artifacts/update-lab/compression-lzma1.json`;
choice `--codec lzma1-1` footprint/allocator probes:
`artifacts/update-lab/code-footprint/lzma-results.json`, `lzma_memory.c`.

LZMA2 does not require multithreading: the number of threads is a separate mode
A single-shot prototype of a conventional LZMA1 is good enough
it is significantly more profitable than Zstd; the previous choice of Zstd took into account the speed
that run preceded the application's transition to LZMA1.
([XZ's leadership](https://tukaani.org/xz/man/xz.1.html))

## Decoder memory

In the measured libzstd, the context of a single decoding takes **95 968 B**.
The implementation uses `ZSTD_decompressDCtx` with a clearly defined magicless format
in a predetermined buffer with a known size
the documentation describes the context’s permanent memory
the streaming decoder also needs a history window.
([Libzstd documentation of memory](https://github.com/facebook/zstd/wiki/Using-libzstd-in-a-memory-constrained-environment))

The 1 MiB window is a history limit, not an application RSS limit
it also holds a compressed component, unpacked native bytes, and then an object graph.
For a large EXE, the main buffer is the unpacked file itself
the component in the example is 256 MiB; this is a separate format/loader parameter.

In LZMA2, the size of the dictionary also affects the unpacking memory; therefore, they were compared
separately 1 and 8 MiB, not just the standard high preset with a large vocabulary.
([XZ's leadership](https://tukaani.org/xz/man/xz.1.html))
Python process peaks in the table include time-out buffers: you can’t
the exact dimensions of C++ decoder workspace.

In the initial selection, the priority was quick unpacking on the device and a limited window.
If the minimum network size is a priority, the LZMA2/1 MiB will remain a priority
if the packer's memory is limited, the Zstd 9 or LZ4 require
separate selection according to the allowable size of the result.

Reproduction:

```powershell
python -m pip install -r tools/update_lab_benchmark_requirements.txt
update_lab_pack corpus artifacts/update-lab/scaled-20000.native.bin
python tools/benchmark_update_compression.py --input R0.native.bin R3.native.bin scaled-20000.native.bin user.bin --output results.json
```

Full numerical results of this run:
`artifacts/update-lab/compression-native-final.json`. The previous C++ implementation used the same level/window
through [public parameters libzstd 1.5.7](https://github.com/facebook/zstd/blob/v1.5.7/lib/zstd.h).
