# cmake -D FROM=<folder> -D TO=<folder inside an app bundle's Resources> -P mirror_folder.cmake
# Makes TO hold exactly what FROM holds: files that FROM no longer has are removed from TO, files that are new or have
# changed are copied, the rest are left alone (so a build that changed no picture copies none). When FROM is not there,
# TO is removed: no pictures in the source, none in the bundle.
# For the Stage's two picture sets (CMakeLists.txt). A plain `cmake -E copy_directory` left an earlier set's files in
# the bundle beside the new ones, and they would have gone into the installed app with them.
# TO is only ever touched when it is a folder directly inside the Resources of an app bundle under one of this
# project's build folders (build-drums/ or build/): anything else is refused, the installed app in dist/ above all.
# On Windows, where there is no bundle, the shape is the Resources folder beside Live Room.exe under the same two
# build folders (docs/windows-port-plan.md 2.4; step W1's build mirrored the three sets there). A Mac accepts only the Mac's shape.
if(NOT DEFINED FROM OR NOT DEFINED TO)
    message(FATAL_ERROR "mirror_folder.cmake: give -D FROM=<folder> -D TO=<folder>")
endif()

if(CMAKE_HOST_WIN32)
    set(shape "/(build-drums|build)/LiveRoom_artefacts/([^/]+/)?Resources/[^/]+$")
    set(shapeSaid "the Resources folder beside Live Room.exe")
else()
    set(shape "/(build-drums|build)/.*\\.app/Contents/Resources/[^/]+$")
    set(shapeSaid "the Resources of an app bundle")
endif()

if(NOT TO MATCHES "${shape}" OR TO MATCHES "/dist/" OR TO MATCHES "/\\.\\./")
    message(FATAL_ERROR "mirror_folder.cmake: ${TO} is not a folder directly inside ${shapeSaid} under build-drums/ or build/")
endif()

if(NOT IS_DIRECTORY "${FROM}")
    file(REMOVE_RECURSE "${TO}")
    return()
endif()

if(IS_DIRECTORY "${TO}")
    file(GLOB_RECURSE there RELATIVE "${TO}" "${TO}/*")

    foreach(one IN LISTS there)
        if(NOT EXISTS "${FROM}/${one}")
            file(REMOVE "${TO}/${one}")
        endif()
    endforeach()

    # folders left with nothing in them, deepest first
    file(GLOB_RECURSE folders LIST_DIRECTORIES true RELATIVE "${TO}" "${TO}/*")
    list(SORT folders ORDER DESCENDING)

    foreach(one IN LISTS folders)
        if(IS_DIRECTORY "${TO}/${one}" AND NOT IS_DIRECTORY "${FROM}/${one}")
            file(GLOB inside "${TO}/${one}/*")

            if(NOT inside)
                file(REMOVE_RECURSE "${TO}/${one}")
            endif()
        endif()
    endforeach()
endif()

execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${FROM}" "${TO}" RESULT_VARIABLE failed)

if(failed)
    message(FATAL_ERROR "could not copy ${FROM} to ${TO}")
endif()
