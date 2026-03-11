set(SOURCES
    lsm_engine.cpp
    memtable.cpp
    wal.cpp
    sstable.cpp
    block.cpp
    compaction.cpp
    lsm_iterator.cpp
)
add_library(lsm STATIC ${SOURCES})
target_include_directories(lsm PUBLIC ${CMAKE_SOURCE_DIR}/src)
