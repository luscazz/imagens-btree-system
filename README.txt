#ifndef PROC_IMAGENS_H
#define PROC_IMAGENS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Estrutura para representar uma imagem PGM carregada em memoria.
 * Contem metadados do cabecalho e matriz bidimensional de pixels.
 * FORMATO PGM SUPORTADO: P2 (ASCII) e P5 (binario)
 * ALOCACAO DINAMICA: pixels alocado como matriz 2D (pixels[altura][largura])
 * para acesso intuitivo pixels[linha][coluna]
 */
typedef struct
{
    char formato[3]; // "P2" (ASCII) ou "P5" (binario)
    int largura;     // Numero de colunas
    int altura;      // Numero de linhas
    int max_cinza;   // Valor maximo de pixel (0-255 ou 0-65535)
    int **pixels;    // Matriz dinamica 2D de pixels
} ImagemPGM;

/*
 * Estrutura de no para lista encadeada de sequencias RLE.
 * Cada no armazena o tamanho de uma sequencia de pixels repetidos.
 * REQUISITO DO PROFESSOR: Usar lista encadeada dinamica ao inves de
 * realloc ou vetor fixo para evitar realocacoes desnecessarias.
 */
typedef struct NoSequencia
{
    int tamanho;              // Tamanho da sequencia de pixels repetidos
    struct NoSequencia *prox; // Ponteiro para proximo no da lista
} NoSequencia;

/*
 * Estrutura para armazenar dados comprimidos usando algoritmo RLE.
 * RLE (Run-Length Encoding) comprime imagens binarias armazenando
 * sequencias de pixels repetidos ao inves de cada pixel individualmente.
 * EXEMPLO: [0,0,0,1,1,0,0,0,0] vira primeiro_pixel=0, lista=[3,2,4]
 * IMPLEMENTACAO: Lista encadeada dinamica conforme especificacao do professor
 * (NAO usa realloc nem vetor fixo - apenas insercoes O(1) no final da lista)
 */
typedef struct
{
    int primeiro_pixel;  // Cor do primeiro pixel (0 ou 1)
    NoSequencia *cabeca; // Ponteiro para primeiro no da lista encadeada
    NoSequencia *cauda;  // Ponteiro para ultimo no (insercao O(1) no final)
    int num_sequencias;  // Quantidade de sequencias armazenadas na lista
} DadosComprimidos;

// CARREGAMENTO E SALVAMENTO DE IMAGENS PGM
ImagemPGM *carregar_imagem_pgm(const char *nome_arquivo);
int salvar_imagem_pgm(ImagemPGM *imagem, const char *nome_arquivo);

// PROCESSAMENTO DE IMAGENS (Limiarizacao Binaria)
void aplicar_limiarizacao(ImagemPGM *imagem, int limiar);

// COMPRESSAO E DESCOMPRESSAO RLE
DadosComprimidos *comprimir_rle(ImagemPGM *imagem);
int **descomprimir_rle(DadosComprimidos *dados, int largura, int altura);

// FUNCIONALIDADE BONUS (Reconstrucao de Imagem Original)
ImagemPGM *criar_imagem_media(ImagemPGM **imagens, int num_imagens);

// GERENCIAMENTO DE MEMORIA
void liberar_imagem(ImagemPGM *imagem);
void liberar_dados_comprimidos(DadosComprimidos *dados);

// FUNCOES AUXILIARES
void imprimir_info_imagem(ImagemPGM *imagem);

#endif