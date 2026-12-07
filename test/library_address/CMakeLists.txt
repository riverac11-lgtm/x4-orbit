add_executable(LibraryAddressTest
  LibraryAddressTest.cpp
  ${REPO_ROOT}/src/util/LibraryAddress.cpp
  ${REPO_ROOT}/src/util/UrlUtils.cpp
)

target_include_directories(LibraryAddressTest PRIVATE
  ${REPO_ROOT}/test/shims
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/util
)

target_link_libraries(LibraryAddressTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(LibraryAddressTest)
