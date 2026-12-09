set(FunctionalTestBin Test-Functional)
add_executable(${FunctionalTestBin}
CompositePredicateTest.cpp
OptionTest.cpp
EitherTest.cpp
)
gtest_discover_tests(${FunctionalTestBin})
target_link_libraries(${FunctionalTestBin} PRIVATE ${FISHNET}::Test ${FISHNET}::Functional)
