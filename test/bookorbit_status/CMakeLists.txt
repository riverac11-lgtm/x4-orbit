# The pure part of x4-orbit's BookOrbit status upload: queue records, time estimates, request JSON.
add_executable(BookOrbitQueueTest
  BookOrbitQueueTest.cpp
  ${REPO_ROOT}/src/util/BookOrbitQueue.cpp
)

target_include_directories(BookOrbitQueueTest PRIVATE
  ${REPO_ROOT}/src
)

target_link_libraries(BookOrbitQueueTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookOrbitQueueTest)
