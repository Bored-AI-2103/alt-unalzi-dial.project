/*
================================================================================
 NOME DO ARQUIVO : action_executor.h
 DESCRIÇÃO       : Executor de ações do Windows para o AltUlanziDial (atalhos
                   de teclado via SendInput, teclas de mídia e bloqueio de tela).
 SAÍDA DE DADOS  : Eventos de entrada sintetizados no Windows ou LockWorkStation.
 SAÍDA DE ERROS  : Retorno booleano indicando sucesso do despacho Win32.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com suporte a atalhos, mídia e LockWorkStation.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#pragma once

#include "action_model.h"

namespace altulanzi {

// Executa uma ActionSpec no Windows (SendInput para teclado/mídia ou LockWorkStation).
bool execute_action(const ActionSpec& action);

}  // namespace altulanzi
