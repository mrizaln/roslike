set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(WARNINGS -Wall -Wextra -Wconversion)
set(LIBS roslike)

function(create_new_target name src)
  add_executable(${name} ${src})
  target_include_directories(${name} PUBLIC include)
  target_link_libraries(${name} PRIVATE ${LIBS})
  target_compile_options(${name} PRIVATE ${WARNINGS})

  ## sanitizer
  ## may require installing additional library for the compiler

  target_compile_options(${name} PRIVATE -fsanitize=address,leak,undefined)
  target_link_options(${name} PRIVATE -fsanitize=address,leak,undefined)

  # target_compile_options(${name} PRIVATE -fsanitize=thread)
  # target_link_options(${name} PRIVATE -fsanitize=thread)
endfunction()

create_new_target(pub_sub pub_sub.cpp)
