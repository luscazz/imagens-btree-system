#ifndef BTREE_H
#define BTREE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * CONFIGURACAO DA ARVORE-B
 * Ordem 3: maximo 2 chaves por no, 3 filhos por no interno
 * Minimo 1 chave por no (exceto raiz que pode ter 0 ou mais)
 */
#define ORDEM_M 3
#define MAX_CHAVES (ORDEM_M - 1)
#define MIN_CHAVES ((ORDEM_M + 1) / 2 - 1)

/*
 * Estrutura para chave composta do indice.
 * ORDENACAO: Primeiro compara nome (strcmp - alfabetica),
 * depois compara limiar (inteiro - numerica crescente).
 * Permite armazenar multiplas versoes da mesma imagem com limiares diferentes.
 */
typedef struct
{
    char nome[256]; // Nome da imagem (ate 255 caracteres + '\0')
    int limiar;     // Valor do limiar aplicado (0-255)
} ChaveComposta;

/*
 * Estrutura representando uma pagina (no) da Arvore-B.
 * Cada pagina e salva no arquivo btree.idx em posicao calculada (RRN * tamanho).
 * VIRTUALIZACAO DA RAIZ: A raiz fica sempre em RAM (noRaizRAM) para otimizar buscas.
 */
typedef struct
{
    short ehFolha;                    // 1 se e folha, 0 se e no interno
    short contadorChaves;             // Numero de chaves atualmente armazenadas
    ChaveComposta chaves[MAX_CHAVES]; // Array de chaves (maximo 2)
    long long dados[MAX_CHAVES];      // Offsets correspondentes no banco.dat
    long long filhos[ORDEM_M + 1];    // RRNs dos filhos (maximo 3 normalmente, +1 para split)
} PaginaB;

// FUNCOES DE INICIALIZACAO E FINALIZACAO
void BTree_Inicializar(const char *nomeArquivo);
void BTree_Finalizar();

// OPERACOES PRINCIPAIS (CRUD)
void BTree_Inserir(ChaveComposta chave, long long offsetDados);
void BTree_Inserir_Lotes(const char *nomeImagemPGM, int *limiares, int numLimiares);
void BTree_Remover(ChaveComposta chave);
int BTree_AtualizarOffset(ChaveComposta chave, long long novo_offset);
int BTree_Buscar(ChaveComposta chave, long long *offsetResultado);

// FUNCOES DE PERCURSO E VISUALIZACAO
void BTree_Percurso_Ordenado();
void BTree_Estatisticas();
void BTree_Imprimir_Paginas();

// FUNCOES AUXILIARES (usadas por banco.c)
PaginaB *lerPagina(long long rrn);
void escreverPagina(long long rrn, PaginaB *p);
long long BTree_ObterRRNRaiz(); // Retorna RRN da raiz atual

// COMPACTACAO DO ARQUIVO DE DADOS
void BTree_Compactar_Arquivo_Dados(const char *arqDadosAntigo, const char *arqDadosNovo);

#endif
