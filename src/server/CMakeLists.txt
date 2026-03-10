set(SOURCES client_session.cpp)
add_library(server STATIC ${SOURCES})
target_link_libraries(server execution planner analyze)
