# Build and verification

The project uses GNU Make, dpkg-deb, Clang, ld64.lld, llvm-lipo, llvm-nm, ldid and Python 3. Tests additionally use GNU libobjc, a host C compiler and Python Unicorn 2.1.4. The builds were checked with LLVM 24 snapshot 6f8de4a69dbc and ldid from L1ghtmann's Linux iOS toolchain. Some older linkers silently output regular arm64 for arm64e. Run the package verifier before trying a build.

From the repository root on Linux, run the following commands. Set HOST_OBJC to -lobjc instead when using the development symlink.

```sh
export HOST_OBJC=-l:libobjc.so.4
make -C NoSplit clean all test arm-test
make -C NoMultitaskingDots
make -C NoMultitaskingDots test
(cd NoMultitaskingDots && sh tests/arm/run.sh)
make -C ReynardDefaultLite
make -C ReynardDefaultLite test
(cd ReynardDefaultLite && sh tests/run-integration.sh)
for f in */build/*.deb; do python3 tests/check_package.py "$f" || exit 1; done
(cd packages && sha256sum -c SHA256SUMS)
```

Each build writes its own build directory and leaves the published packages alone. The imports directories contain minimal linker declarations. There is no Apple framework binary in the repository.

The tests use simulated classes and a mock runtime. The ARM simulation checks the view lifecycle, while the drag decisions run in the host tests. Browser tests use synthetic app requests and URLs. They do not open web pages. Package checks verify the filter, file list, target architectures, deployment target, library imports and embedded page hashes. These checks cannot validate the actual iPadOS gesture path, app registration, link delivery or compatibility with other installed tweaks.


## NoSplit checks

Use Python 3.9 or later and GNU libobjc4 on Linux. The NoSplit tests also require pthreads. Run the commands above with assertions enabled. The package check uses llvm-nm from the matching LLVM toolchain to compare actual imports in each slice to a fixed list.

- `make -C NoSplit test` runs 55 synthetic Objective-C policy cases, including concurrent queries and competing writers. It also tests file handling, device and build guards, callback scheduling, log output, and offline log diagnosis.
- `make -C NoSplit arm-test` runs the same 32 simulated startup scenarios on two compiled ARM targets with Unicorn. Runtime services and file output are stand-ins. The mock uses `-fno-jump-tables` to avoid a compiler-generated pointer table that would need a dynamic loader. The package build uses normal compiler defaults. Native tests check the real line formatting and filesystem routines separately.
- `python3 tests/check_package.py packages/NoSplit-0.2.0.deb` checks the published artifact independent of the build tree. A different compiler may generate different imports. Review any difference before changing the allowlist.

See [NoSplit findings](NoSplit/FINDINGS.md) for the limits of these tests and [first-run checks](NoSplit/README.md#first-test) for physical validation.
