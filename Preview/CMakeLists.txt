cmake_minimum_required(VERSION 3.21)

project(TingYuAppearanceStudio)

add_executable(MoqiCandidatePreview WIN32
    main.cpp
)

target_link_libraries(MoqiCandidatePreview
    tingyu_ui
    gdi32
    user32
    comdlg32
)

set_target_properties(MoqiCandidatePreview PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
)