cmake_minimum_required(VERSION 3.16)
project(PrometheusChess VERSION 0.2.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(EMSCRIPTEN)
  add_executable(prometheus_wasm web/wasm.cpp)
  set_target_properties(prometheus_wasm PROPERTIES OUTPUT_NAME prometheus SUFFIX ".js")
  target_link_options(prometheus_wasm PRIVATE
    "--no-entry" "-sMODULARIZE=1" "-sEXPORT_NAME=createPrometheusModule" "-sENVIRONMENT=worker"
    "-sALLOW_MEMORY_GROWTH=1" "-sINITIAL_MEMORY=67108864"
    "-sEXPORTED_FUNCTIONS=_prometheus_bestmove,_prometheus_evaluate,_prometheus_nodes,_malloc,_free"
    "-sEXPORTED_RUNTIME_METHODS=ccall"
  )
  target_compile_options(prometheus_wasm PRIVATE -O3)
else()
  add_executable(prometheus src/main.cpp)
  if(MSVC)
    target_compile_options(prometheus PRIVATE /W4 /O2)
  else()
    target_compile_options(prometheus PRIVATE -Wall -Wextra -O3)
  endif()
endif()
