cmake_minimum_required(VERSION 3.18)
project(lmflow_plugin_template VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(lmflow CONFIG REQUIRED)

# Build the out-of-tree plugin binary (.so on Linux, .dylib on macOS, .dll on Windows).
# The exact same binary loads in both the `lmflow` CLI (LMFLOW_KERNEL_PATH) and
# Python (`lmflow.load_plugin(...)`).
lmflow_add_plugin(lmflow_threshold_plugin
  src/plugin.cc
)
target_include_directories(lmflow_threshold_plugin PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

include(CTest)
if(BUILD_TESTING)
  # 1. Standalone KernelRunner unit test (links lmflow::core_static).
  add_executable(threshold_kernel_test tests/threshold_kernel_test.cc)
  target_include_directories(threshold_kernel_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(threshold_kernel_test PRIVATE lmflow::core_static)
  add_test(NAME threshold_kernel_test COMMAND threshold_kernel_test)

  # 2. End-to-end CLI plugin discovery, contract probing, and pipeline smoke tests.
  if(TARGET lmflow::cli)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
      add_test(
        NAME cli_contract_probe
        COMMAND "${Python3_EXECUTABLE}" -c
          "import json, os, subprocess, sys; env = dict(os.environ, LMFLOW_KERNEL_PATH=sys.argv[2]); out = subprocess.check_output([sys.argv[1], 'kernels', '--json', '--contracts'], env=env, text=True); data = json.loads(out); by_name = {k['name']: k for k in data['kernels']}; k = by_name['ThresholdKernel']; c = k['contract']; assert c['status'] == 'declared', c; assert [p['type'] for p in c['inputs']] == ['I64'], c; assert [p['type'] for p in c['outputs']] == ['I64'], c; print('cli_contract_probe: OK', c)"
          "$<TARGET_FILE:lmflow::cli>"
          "$<TARGET_FILE_DIR:lmflow_threshold_plugin>"
      )
    endif()

    add_test(
      NAME cli_pipeline_smoke
      COMMAND "${CMAKE_COMMAND}" -E env
        "LMFLOW_KERNEL_PATH=$<TARGET_FILE_DIR:lmflow_threshold_plugin>"
        "$<TARGET_FILE:lmflow::cli>" run
        "${CMAKE_CURRENT_SOURCE_DIR}/examples/pipeline.yaml"
        --trace "${CMAKE_CURRENT_BINARY_DIR}/pipeline.trace.json"
        --diag-dot "${CMAKE_CURRENT_BINARY_DIR}/pipeline.diag.dot"
    )
  endif()
endif()
