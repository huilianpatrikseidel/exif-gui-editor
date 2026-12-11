# Generates ege_embedded_locales.hpp / .cpp from assets/locales/*.json
# so ExifGuiEditor runs as a self-contained app with zero external locale folder dependency.

file(MAKE_DIRECTORY "${OUT_DIR}")

function(ege_embed_file file_path var_name out_decls out_defs)
    file(READ "${file_path}" hex_content HEX)
    string(LENGTH "${hex_content}" hex_len)
    math(EXPR byte_len "${hex_len} / 2")

    # Format hex bytes into C++ array
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," c_bytes "${hex_content}")
    # Wrap lines nicely for fast clang/msvc parsing
    string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],){16})" "\\1\n    " c_bytes_wrapped "${c_bytes}")

    set(decl "std::string_view ${var_name}() noexcept;\n")
    string(CONCAT def
        "std::string_view ${var_name}() noexcept {\n"
        "    static constexpr unsigned char kData[${byte_len}] = {\n"
        "    ${c_bytes_wrapped}\n"
        "    };\n"
        "    return {reinterpret_cast<const char*>(kData), ${byte_len}};\n"
        "}\n\n")

    set(${out_decls} "${${out_decls}}${decl}" PARENT_SCOPE)
    set(${out_defs} "${${out_defs}}${def}" PARENT_SCOPE)
endfunction()

set(DECLS "")
set(DEFS "")
ege_embed_file("${LOCALES_DIR}/en-US.json" "localeEnUsJson" DECLS DEFS)
ege_embed_file("${LOCALES_DIR}/pt-BR.json" "localePtBrJson" DECLS DEFS)

string(CONCAT HPP_CONTENT
    "#pragma once\n"
    "#include <string_view>\n\n"
    "namespace ege::embedded {\n"
    "${DECLS}"
    "} // namespace ege::embedded\n"
)

string(CONCAT CPP_CONTENT
    "#include \"ege_embedded_locales.hpp\"\n\n"
    "namespace ege::embedded {\n"
    "${DEFS}"
    "} // namespace ege::embedded\n"
)

file(WRITE "${OUT_HPP}" "${HPP_CONTENT}")
file(WRITE "${OUT_CPP}" "${CPP_CONTENT}")
