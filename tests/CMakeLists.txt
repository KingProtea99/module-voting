# Module unit tests (not copied into projects). Built alone against the engine core (mealkit_core):
#   cmake -S tests -B build/tests -G Ninja -DMEALKIT_ROOT=<engine folder> -DMEALKIT_HEADLESS_ONLY=ON
#   cmake --build build/tests && build/tests/bin/voting_tests
# Module code is included as in a project, #include "voting/..." (forwarding headers in the build folder).
cmake_minimum_required(VERSION 3.25)
project(voting_tests LANGUAGES CXX)
file(TO_CMAKE_PATH "${MEALKIT_ROOT}" MEALKIT_ROOT)
include(${MEALKIT_ROOT}/cmake/MealKit.cmake)

get_filename_component(module_dir "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
file(GLOB_RECURSE module_headers CONFIGURE_DEPENDS "${module_dir}/sim/*.h" "${module_dir}/view/*.h")
foreach(h IN LISTS module_headers)
    file(RELATIVE_PATH rel "${module_dir}" "${h}")
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/inc/voting/${rel}" CONTENT "#include \"${h}\"\n" @ONLY)
endforeach()

add_executable(voting_tests Tests.cpp "${module_dir}/sim/VoteSystem.cpp")
target_link_libraries(voting_tests PRIVATE mealkit_core)
target_include_directories(voting_tests PRIVATE "${CMAKE_BINARY_DIR}/inc")
target_compile_definitions(voting_tests PRIVATE VOTING_MODULE_DIR="${module_dir}")
