#ifndef BANCO_H
#define BANCO_H

#include "proc_imagens.h"
#include "btree.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARQUIVO_DADOS "banco.dat"
#define ARQUIVO_INDICES "btree.idx"

/*
 * Estrutura principal para gerenciar o banco de dados de imagens.
 * Os indices sao gerenciados pela Arvore-B (btree.c).
 * O banco apenas gerencia o arquivo de dados (banco.dat) com imagens comprimidas.
 */
typedef struct
{
    FILE *arquivo_dados; // Arquivo binario com imagens comprimidas (RLE)
} BancoDados;

// FUNCOES DE GERENCIAMENTO DO BANCO
BancoDados *inicializar_banco();
void fechar_banco(BancoDados *banco);

// OPERACOES PRINCIPAIS (CRUD)
int inserir_imagem(BancoDados *banco, const char *nome_arquivo, const char *nome_imagem, int limiar);
int inserir_imagem_multiplos_limiares(BancoDados *banco, const char *nome_arquivo, const char *nome_imagem, int *limiares, int num_limiares);
int remover_imagem(BancoDados *banco, const char *nome_imagem, int limiar);
int recuperar_imagem(BancoDados *banco, const char *nome_imagem, int limiar, const char *nome_arquivo_saida);
void listar_imagens(BancoDados *banco);

// COMPACTACAO DO BANCO DE DADOS
int compactar_banco(BancoDados *banco);

// FUNCIONALIDADE BONUS (Reconstrucao de Imagem Original)
int criar_imagem_media_banco(BancoDados *banco, const char *nome_imagem, const char *nome_arquivo_saida);

#endif
