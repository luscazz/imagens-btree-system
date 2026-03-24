#ifndef INTERFACE_MENU_H
#define INTERFACE_MENU_H

#include "btree.h"
#include "banco.h"

// INTERFACE PRINCIPAL
void exibir_menu_principal();
int executar_sistema();

// PROCESSAMENTO DAS OPCOES DO MENU
void processar_inserir_imagem();
void processar_inserir_multiplos_limiares();
void processar_remover_imagem();
void processar_recuperar_imagem();
void processar_listar_imagens();
void processar_compactar_banco();
void processar_imagem_media();
void processar_estatisticas();
void processar_imprimir_paginas();

// FUNCOES AUXILIARES DE ENTRADA
void limpar_buffer();
void pausar_programa();
int ler_inteiro_validado(const char *prompt);

#endif
