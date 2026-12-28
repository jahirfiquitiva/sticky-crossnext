add_executable(ProgressiveJpegTest
  ProgressiveJpegTest.cpp
  ${REPO_ROOT}/lib/ProgressiveJpeg/ProgressiveJpeg.cpp
)

target_compile_definitions(ProgressiveJpegTest PRIVATE CHECKERS_JPG="${CMAKE_CURRENT_SOURCE_DIR}/checkers.jpg")

target_include_directories(ProgressiveJpegTest PRIVATE
  ${REPO_ROOT}/lib/ProgressiveJpeg
  ${REPO_ROOT}/lib/Memory
)

target_link_libraries(ProgressiveJpegTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ProgressiveJpegTest)
