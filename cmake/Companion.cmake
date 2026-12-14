# SPDX-License-Identifier: AGPL-3.0-only
get_filename_component(companion "${editor}" NAME)
set(mesh "resources/noire-six/NoireSix.glb")
if(IS_SYMLINK "${dir}")
    message(FATAL_ERROR "Use a fresh build directory")
endif()
foreach(item IN ITEMS "${companion}" "editor.json" "resources" "resources/noire-six"
        "${mesh}" "resources/noire-six/NOTICE")
    if(IS_SYMLINK "${dir}/${item}")
        message(FATAL_ERROR "Refuse to follow a link when staging the companion")
    endif()
endforeach()
file(MAKE_DIRECTORY "${dir}/resources/noire-six")
configure_file("${editor}" "${dir}/${companion}" COPYONLY)
configure_file("${geometry}" "${dir}/${mesh}" COPYONLY)
configure_file("${source}/resources/noire-six/NOTICE" "${dir}/resources/noire-six/NOTICE" COPYONLY)
file(SHA256 "${dir}/${mesh}" model)
if(NOT model STREQUAL "f6ed793a95571ff1dd71433c756fb2e054a0e13878d370fb832724662672cffe")
    message(FATAL_ERROR "Expected the matching runtime geometry")
endif()
file(SHA256 "${dir}/${companion}" code)
file(READ "${dir}/manifest.json" manifest LIMIT 8192)
string(JSON processor GET "${manifest}" sha256)
string(JSON id GET "${manifest}" id)
file(WRITE "${dir}/editor.json"
    "{\"format\":\"ayeditor\",\"abi\":1,\"id\":\"${id}\",\"backend\":\"qt6-widgets\","
    "\"processorSha256\":\"${processor}\",\"module\":\"${companion}\",\"sha256\":\"${code}\","
    "\"asset\":\"${mesh}\",\"assetSha256\":\"${model}\"}\n")
