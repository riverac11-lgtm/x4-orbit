# The text of the update failure log (src/network/UpdateLog), which OtaUpdater writes to the card.
add_executable(UpdateLogTest
  UpdateLogTest.cpp
  ${REPO_ROOT}/src/network/UpdateLog.cpp
)

target_include_directories(UpdateLogTest PRIVATE
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/SecureNet/include
)

target_link_libraries(UpdateLogTest PRIVATE
  GTest::gtest_main
)

gtest_discover_tests(UpdateLogTest)
