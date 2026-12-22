# Packages the embedded factory preset bank (KlangPresets.zip).
#
# Factory rule: Init.xml from the presets root plus every subfolder except
# Tutorial. Other root XML files and the Tutorial folder are local/user
# experiments and must never be shipped as factory content, even if they are
# present in the working tree during a release build.

if(NOT DEFINED SOURCE_DIR OR NOT DEFINED STAGING_DIR OR NOT DEFINED OUTPUT_FILE)
    message(FATAL_ERROR "package-factory-presets: SOURCE_DIR, STAGING_DIR and OUTPUT_FILE are required")
endif()

file(REMOVE "${OUTPUT_FILE}")
file(REMOVE_RECURSE "${STAGING_DIR}")
file(MAKE_DIRECTORY "${STAGING_DIR}")

if(EXISTS "${SOURCE_DIR}/Init.xml")
    file(COPY "${SOURCE_DIR}/Init.xml" DESTINATION "${STAGING_DIR}")
endif()

file(GLOB children LIST_DIRECTORIES true RELATIVE "${SOURCE_DIR}" "${SOURCE_DIR}/*")

foreach(child IN LISTS children)
    if(IS_DIRECTORY "${SOURCE_DIR}/${child}" AND NOT child STREQUAL "Tutorial")
        file(GLOB_RECURSE presetFiles RELATIVE "${SOURCE_DIR}/${child}"
             "${SOURCE_DIR}/${child}/*.xml")

        foreach(presetFile IN LISTS presetFiles)
            get_filename_component(presetDir "${presetFile}" DIRECTORY)
            set(targetDir "${STAGING_DIR}/${child}/${presetDir}")
            file(MAKE_DIRECTORY "${targetDir}")
            file(COPY "${SOURCE_DIR}/${child}/${presetFile}" DESTINATION "${targetDir}")
        endforeach()
    endif()
endforeach()

execute_process(
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${OUTPUT_FILE}" --format=zip .
    WORKING_DIRECTORY "${STAGING_DIR}"
    RESULT_VARIABLE result)

file(REMOVE_RECURSE "${STAGING_DIR}")

if(NOT result EQUAL 0)
    message(FATAL_ERROR "package-factory-presets: tar failed (${result})")
endif()
