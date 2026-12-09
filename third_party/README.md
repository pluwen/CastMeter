# third_party

占位目录。三方依赖由根 `CMakeLists.txt` 通过 CMake FetchContent 固定版本拉取
：

- JUCE 8.0.9
- libebur128 v1.2.6
- Catch2 v3.16.1（仅测试）

实际源码在构建目录 `build/_deps/` 下，不入库。
