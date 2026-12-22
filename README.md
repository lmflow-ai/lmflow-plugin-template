# lmflow-plugin-template

A 5-minute starter template for building, testing, and shipping out-of-tree C++17 kernel plugins against a prebuilt [LMFlow](https://github.com/lmflow-ai/lmflow) `v0.5.x+` native SDK (Core ABI v6 / Plugin ABI v3) — **without cloning or compiling the LMFlow monorepo**.

## What is included

| Path | Purpose |
| --- | --- |
| [`CMakeLists.txt`](CMakeLists.txt) | `find_package(lmflow CONFIG REQUIRED)` + `lmflow_add_plugin()` + CTest wiring |
| [`plugin.yaml`](plugin.yaml) | Plugin manifest convention (ABI versions, kernel contracts, options, metadata, counters) |
| [`src/threshold_kernel.hpp`](src/threshold_kernel.hpp) | Idiomatic C++17 kernel (`GetContract`, `Initialize`, `BeginRun`, `Process`, `EndRun`, metadata, counters) |
| [`src/plugin.cc`](src/plugin.cc) | Plugin entry points via `<lmflow/plugin.hpp>` + `LMFLOW_DEFINE_KERNEL_PLUGIN()` |
| [`tests/threshold_kernel_test.cc`](tests/threshold_kernel_test.cc) | Standalone `lmflow::KernelRunner` unit tests (multi-run state, option validation, contract enforcement) |
| [`examples/pipeline.yaml`](examples/pipeline.yaml) | Runnable YAML graph (`RangeSourceKernel` -> `ThresholdKernel` -> `type: route` -> `SinkKernel`) |
| [`tests/python_smoke.py`](tests/python_smoke.py) | Verifies the exact same plugin binary loads in Python via `lmflow.load_plugin()` |
| [`.github/workflows/ci.yml`](.github/workflows/ci.yml) | Linux + macOS CI downloading a released LMFlow native SDK archive |

## 5-minute quickstart

### 1. Download a prebuilt LMFlow native SDK

Download the `v0.5.x+` native SDK archive for your platform from [LMFlow Releases](https://github.com/lmflow-ai/lmflow/releases) (or use a local `cmake --install` prefix):

```bash
# Example for Linux x86_64 (use macos-arm64 on Apple Silicon)
mkdir -p sdk
curl -fL "https://github.com/lmflow-ai/lmflow/releases/latest/download/lmflow-v0.7.0-linux-x86_64.tar.gz" \
  | tar xz -C sdk --strip-components=1
```

### 2. Configure, build, and test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/sdk"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

CTest runs:
1. `threshold_kernel_test` — in-process `lmflow::KernelRunner` unit tests.
2. `cli_contract_probe` — verifies `lmflow kernels --json --contracts` discovers `ThresholdKernel` with its declared `I64 -> I64` contract.
3. `cli_pipeline_smoke` — runs `examples/pipeline.yaml` through `lmflow run` and writes `pipeline.trace.json` + `pipeline.diag.dot`.

### 3. Run from the CLI (`LMFLOW_KERNEL_PATH`)

```bash
export LMFLOW_KERNEL_PATH="$PWD/build"

# Inspect discovered kernels and static port contracts
./sdk/bin/lmflow kernels --json --contracts

# Run the sample pipeline with runtime tracing and diagnostic DOT output
./sdk/bin/lmflow run examples/pipeline.yaml \
  --trace build/pipeline.trace.json \
  --diag-dot build/pipeline.diag.dot
```

### 4. Load the exact same binary in Python

No separate build is required for Python — pass the compiled plugin file directly to `lmflow.load_plugin()`:

```bash
python3 tests/python_smoke.py build/liblmflow_threshold_plugin.so   # .dylib on macOS, .dll on Windows
```

## Turning this template into your own plugin

1. **Rename** the CMake project and plugin target in `CMakeLists.txt` (`lmflow_add_plugin(my_plugin ...)`).
2. **Replace** `src/threshold_kernel.hpp` with your kernel(s) and register them with `LMFLOW_REGISTER_KERNEL_AS(ns::MyKernel, "MyKernel")` in `src/plugin.cc`.
3. **Declare port contracts** in `static void GetContract(lmflow::Contract& c)` using built-in types (`LMFLOW_TYPE_BUFFER`, `LMFLOW_TYPE_I64`, `LMFLOW_TYPE_F64`, `LMFLOW_TYPE_STR`, `LMFLOW_TYPE_BYTES`, `LMFLOW_TYPE_BOOL`) so cross-language graphs and `lmflow kernels --contracts` can validate edges statically.
4. **Keep `plugin.yaml` up to date** with your kernel names, options, emitted metadata keys, and counters.
5. **Pin ABI expectations**: Core ABI v6 and Plugin ABI v3 are frozen (additive-only) across the `0.5.x` series. Plugins built with `lmflow_add_plugin()` run unchanged across patch releases.

## License

Apache-2.0 — see [`LICENSE`](LICENSE).
