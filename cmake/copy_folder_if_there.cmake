# cmake -D FROM=<folder> -D TO=<folder> -P copy_folder_if_there.cmake
# Copies a folder as `cmake -E copy_directory` does, and does nothing when the folder is not there. For artwork that
# arrives after the app's build was set up (CMakeLists.txt: the equipment room's catalogue): looked for each time the
# app is linked, so nobody has to run cmake again when the pictures come.
if(NOT DEFINED FROM OR NOT DEFINED TO)
    message(FATAL_ERROR "copy_folder_if_there.cmake: give -D FROM=<folder> -D TO=<folder>")
endif()

if(IS_DIRECTORY "${FROM}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_directory "${FROM}" "${TO}" RESULT_VARIABLE failed)

    if(failed)
        message(FATAL_ERROR "could not copy ${FROM} to ${TO}")
    endif()
endif()
