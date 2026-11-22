set(FETCHCONTENT_QUIET FALSE)

include(FetchContent)

# example
# ~~~~~~~

# FetchContent_Declare(
#   vkfw
#   GIT_REPOSITORY https://github.com/Cvelth/vkfw
#   GIT_TAG d8bc2f96aa083037ce75b998ec2ac23f9b7782b8)
# FetchContent_MakeAvailable(vkfw)

# add_library(vkfw INTERFACE)
# target_include_directories(vkfw INTERFACE ${vkfw_SOURCE_DIR}/include)
# target_link_libraries(vkfw INTERFACE glfw)

# add_library(fetch::vkfw ALIAS vkfw)

# ~~~~~~~

# circbuf
# ~~~~~~~
FetchContent_Declare(
  circbuf
  GIT_REPOSITORY https://github.com/mrizaln/circbuf
  GIT_TAG v0.2.0)
FetchContent_MakeAvailable(circbuf)

add_library(fetch::circbuf ALIAS circbuf)
