cmake_minimum_required(VERSION 3.21)

project(TingYuUi LANGUAGES CXX)

# Shared 听雨 rendering core. Deliberately free of TSF / libIME2 / protobuf so
# the text service DLL and the appearance tuner draw identical pixels.
add_library(tingyu_ui STATIC
    TingYuBrand.h
    TingYuStyle.h
    TingYuDraw.h
    TingYuDraw.cpp
    TingYuCandidateView.h
    TingYuCandidateView.cpp
)

target_include_directories(tingyu_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(tingyu_ui PUBLIC
    gdiplus
    gdi32
    user32
    msimg32
)

set_target_properties(tingyu_ui PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON
)