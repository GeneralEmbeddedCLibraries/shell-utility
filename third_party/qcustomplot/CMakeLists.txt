# QCustomPlot 2.1.1 (https://www.qcustomplot.com), GPLv3
add_library(qcustomplot STATIC
    qcustomplot.h
    qcustomplot.cpp
)

target_include_directories(qcustomplot PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(qcustomplot PUBLIC Qt6::Widgets Qt6::PrintSupport)

# Vendored code predates Qt 6 deprecations; silence them here only (PRIVATE),
# our own sources keep the warnings
target_compile_definitions(qcustomplot PRIVATE QT_NO_DEPRECATED_WARNINGS)

# qcustomplot.cpp exceeds the default COFF section limit in MinGW debug builds
if(MINGW)
    target_compile_options(qcustomplot PRIVATE -Wa,-mbig-obj)
endif()
