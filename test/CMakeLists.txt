include(cmake/fetched-libs.cmake)

add_executable(roslike_test roslike_test.cpp)
target_link_libraries(roslike_test PRIVATE Boost::ut roslike)
target_compile_features(roslike_test PRIVATE cxx_std_23)

if(NOT MSVC)
  target_compile_options(roslike_test PRIVATE -Wall -Wextra -Wconversion)
  # target_compile_options(roslike_test PRIVATE -fsanitize=address,leak,undefined)
  # target_link_options(roslike_test PRIVATE -fsanitize=address,leak,undefined)
  target_compile_options(roslike_test PRIVATE -fsanitize=thread)
  target_link_options(roslike_test PRIVATE -fsanitize=thread)
else()
  target_link_options(roslike_test PRIVATE /W4)
endif()

add_test(NAME roslike_test COMMAND $<TARGET_FILE:roslike_test>)
# add_custom_command(
#   TARGET roslike_test
#   POST_BUILD
#   COMMAND $<TARGET_FILE:roslike_test>
# )
