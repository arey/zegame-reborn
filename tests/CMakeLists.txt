include(Catch)

add_executable(zegame_tests
    test_compat.cpp
    test_engine.cpp
)
target_link_libraries(zegame_tests PRIVATE zegame_engine Catch2::Catch2WithMain)
catch_discover_tests(zegame_tests)

add_test(NAME zegame_starts COMMAND zegame)
