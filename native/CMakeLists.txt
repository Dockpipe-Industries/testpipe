cmake_minimum_required(VERSION 3.21.1)
project(TestPipeActions LANGUAGES CXX)
find_package(PipeLangModel 0.1.0 EXACT CONFIG REQUIRED)
set(PIPEVIEW_EXPORT_ONLY ON)
set(PIPEKIT_CACHE "" CACHE PATH "Installed PipeKit.Controls cache")
pipelang_add_desktop_form(actions BACKEND native MODEL Actions.pipe VIEW Actions.pview
    NAMESPACE explorer_actions CACHE "${PIPEKIT_CACHE}")
