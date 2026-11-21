# Implementation validation

22 November 2026. Local runs of the uncommitted working tree in the
`gyldan-wz-lens-conformance` lane. No GCI matrix and no hosted CI have run.

## Suite

Each configuration runs 66 CTest entries:

- 63 GoogleTest cases, covering:
  - The JSONTestSuite categories: 66 must-accept cases, 152 must-reject cases
    (each with its expected fault), 5 accepted and 27 refused
    implementation-defined cases, the two duplicate-key cases this parser
    refuses by requirement, and 500-deep, 100,000-deep and open-object nesting.
  - Integers from zero to 2,000 digits, the signed and unsigned 64-bit limits,
    and `-0`.
  - Reals: correct rounding at halfway cases, the smallest subnormal, the
    largest double, retained text, overflow refusal and signed-zero underflow.
  - Every escape, every `\u` encoding length, surrogate pairs, lone and
    mismatched surrogates, and all 32 unescaped control characters.
  - UTF-8: every scalar value from U+0000 to U+10FFFF accepted; overlong,
    surrogate, above-maximum, never-occurring and truncated sequences refused;
    the reported offset of each.
  - Error fault, damage, byte offset, line and column for 25 placements.
  - Views, order, lookup, duplicates, nesting at and past a limit, and
    1,000,000-deep input with a matching limit.
  - Moves keeping views valid, and two translation units.
  - Allocation failure at every allocation of a parse, with no bytes left
    allocated.
- `SourceRules`: gyldan-testing's braced-control-flow and no-preprocessor-conditional check.
- `Consumer.subdirectory` and `Consumer.package`: gyldan-testing's consumer checks.
- Every public and detail header compiles as its own translation unit
  (`gyldan_check_headers`).

## Results

| Host | Compiler | Preset | Result |
| --- | --- | --- | --- |
| Windows 11 x64 | MSVC 19.44.35228 (VS 2022 Build Tools), CMake 3.31.6 | debug | 66/66 pass |
| Windows 11 x64 | MSVC 19.44.35228 (VS 2022 Build Tools), CMake 3.31.6 | release | 66/66 pass |
| WSL Ubuntu 26.04 x86-64, mounted workspace | GCC 14.3.0, CMake 4.2.3 | debug | 66/66 pass |
| WSL Ubuntu 26.04 x86-64, mounted workspace | Clang 18.1.8, ASan and UBSan, CMake 4.2.3 | sanitize | 66/66 pass |

GoogleTest was not downloaded. Each configure used the presets with the
pinned v1.17.0 source already present in the lane:

```sh
cmake --preset debug -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<lane>/gyldan-bigint/build/debug-Windows/_deps/googletest-src -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build --preset debug
ctest --preset debug
```

WSL used `CXX=g++-14` or `CXX=clang++-18` and the `debug-Linux` copy of the
same source.

## Gaps

- No macOS, Raspberry Pi or Windows 10 runs. Floating-point `std::from_chars`
  needs libstdc++ 11, MSVC 19.24 or libc++ 20 or later. Older Apple toolchains
  lack it.
- clang-format 19.1.5 is not installed on this machine, so formatting was
  not checked by the tool.
- There is no `.github/workflows/ci.yml`. The repository has no remote, and
  its dependencies are sibling sources.
