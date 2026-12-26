# vim:ts=2:sw=2:et

# Catch2 is the test framework (task 2.1). The tag is pinned and fetched on
# configure, so no Catch2 install is needed.
set(EIXX_CATCH2_TAG "v3.16.1" CACHE STRING "Catch2 tag fetched for the tests")
include(FetchContent)
FetchContent_Declare(Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        ${EIXX_CATCH2_TAG}
  GIT_SHALLOW    TRUE)
set(CATCH_INSTALL_DOCS    OFF CACHE BOOL "" FORCE)
set(CATCH_INSTALL_EXTRAS  OFF CACHE BOOL "" FORCE)
set(CATCH_INSTALL_HELPERS OFF CACHE BOOL "" FORCE)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.14)
  FetchContent_MakeAvailable(Catch2)
else()
  FetchContent_GetProperties(Catch2)
  if(NOT catch2_POPULATED)
    FetchContent_Populate(Catch2)
    add_subdirectory(${catch2_SOURCE_DIR} ${catch2_BINARY_DIR})
  endif()
endif()

list(APPEND TEST_SRCS
  test_eterm.cpp
  test_eterm_encode.cpp
  test_eterm_format.cpp
  test_eterm_match.cpp
  test_eterm_pool.cpp
  test_eterm_refc.cpp
)

if (NOT EIXX_MARSHAL_ONLY)
  list(APPEND TEST_SRCS
    test_mailbox.cpp
    test_node.cpp
    test_transport_order.cpp
    test_node_api.cpp
    test_transport_concept.cpp
  )
  # Tests of the asio backend's adapters. Not built with corosio.
  if(EIXX_TRANSPORT STREQUAL "asio")
    list(APPEND TEST_SRCS test_transport_asio.cpp)
  endif()
endif()

# This must be AFTER link_directories
add_executable(test-eterm ${TEST_SRCS})
target_include_directories(test-eterm PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(
  test-eterm
  Catch2::Catch2WithMain
  eixx
  ${Erlang_EI_LIBRARIES}
)

if(CMAKE_SYSTEM_NAME STREQUAL Linux OR
   CMAKE_SYSTEM_NAME STREQUAL Android)
  add_executable(test-perf test_perf.cpp)
  target_link_libraries(
    test-perf
    eixx
    ${Erlang_EI_LIBRARIES}
  )
endif()

if (NOT EIXX_MARSHAL_ONLY)
  add_executable(test-connect test_async_queue.cpp)
  target_link_libraries(
    test-connect
    Catch2::Catch2WithMain
    eixx
    ${Erlang_EI_LIBRARIES}
  )

  add_executable(test-lockfree test_lockfree_queue.cpp)
  target_link_libraries(
    test-lockfree
    Catch2::Catch2WithMain
    eixx
    ${Erlang_EI_LIBRARIES}
  )

  install(
    TARGETS
      test-eterm
    RUNTIME DESTINATION test
  )

  if(CMAKE_SYSTEM_NAME STREQUAL Linux OR
     CMAKE_SYSTEM_NAME STREQUAL Android)
    install(
      TARGETS
        test-perf
      RUNTIME DESTINATION test
    )
  endif()
endif()

install(
  TARGETS
    test-eterm
  RUNTIME DESTINATION test
)

if(CMAKE_SYSTEM_NAME STREQUAL Linux OR
   CMAKE_SYSTEM_NAME STREQUAL Android)
  install(
    TARGETS
      test-perf
    RUNTIME DESTINATION test
  )
endif()

# corosio transport: the adapter tests need only Corosio, Capy, and Catch2.
if(EIXX_TRANSPORT STREQUAL "corosio")
  add_executable(test-corosio test_transport_corosio.cpp)
  target_link_libraries(test-corosio
    PRIVATE
    Catch2::Catch2WithMain
    Boost::corosio
    Boost::capy)
endif()
