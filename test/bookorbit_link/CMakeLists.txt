add_executable(BookOrbitLinkTest
  BookOrbitLinkTest.cpp
  ${REPO_ROOT}/src/util/BookOrbitLinkState.cpp
  ${REPO_ROOT}/src/util/BookOrbitPushLog.cpp
)

target_include_directories(BookOrbitLinkTest PRIVATE
  ${REPO_ROOT}/src/util
)

target_link_libraries(BookOrbitLinkTest PRIVATE
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitLinkTest)
