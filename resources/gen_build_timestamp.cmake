# ==============================================================================
#  NOME DO ARQUIVO : gen_build_timestamp.cmake
#  DESCRIÇÃO       : Gera um arquivo C++ mínimo com a data/hora exata do build
#                    para que a janela About exiba sempre a última compilação.
#  SAÍDA DE DADOS  : Arquivo build_timestamp.cpp no diretório de build.
#  SAÍDA DE ERROS  : Erros de gravação reportados pelo CMake.
#  VERSÃO ATUAL    : 1.0
# ------------------------------------------------------------------------------
#  HISTÓRICO DE VERSÕES (CHANGELOG):
#  [v1.0] - Versão inicial do gerador de timestamp de build.
#           Linhas afetadas: Estrutura base inicial.
# ==============================================================================

string(TIMESTAMP NOW_TS "%d-%m-%Y %H:%M:%S")
file(WRITE "${OUT_FILE}"
    "namespace altulanzi { const wchar_t* get_compiled_build_timestamp() { return L\"${NOW_TS}\"; } }\n"
)
