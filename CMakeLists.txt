cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(respeaker_xvf3800Key)

# model slowa kluczowego wgrywany do partycji "kws" razem z firmware (idf.py flash)
# moje.kws = siec wytrenowana na wlasnych nagraniach; punapu.kws = startowa, tylko glosy syntezatora
set(KWS_MODEL "${CMAKE_SOURCE_DIR}/kws/models/moje.kws")
if(NOT EXISTS ${KWS_MODEL})
    set(KWS_MODEL "${CMAKE_SOURCE_DIR}/kws/models/punapu.kws")
endif()
if(EXISTS ${KWS_MODEL})
    esptool_py_flash_to_partition(flash "kws" "${KWS_MODEL}")
endif()
