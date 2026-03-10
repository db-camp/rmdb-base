set(SOURCES planner.cpp)
add_library(planner STATIC ${SOURCES})
target_link_libraries(planner system record index)
