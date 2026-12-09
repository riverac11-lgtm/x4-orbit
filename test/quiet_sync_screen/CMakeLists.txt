add_executable(QuietSyncScreenTest
  QuietSyncScreenTest.cpp
)

target_include_directories(QuietSyncScreenTest PRIVATE
  ${REPO_ROOT}/src
)

target_link_libraries(QuietSyncScreenTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(QuietSyncScreenTest)
