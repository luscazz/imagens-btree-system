/*
 * MODULO: proc_imagens.c
 * RESPONSABILIDADE: Processamento e manipulacao de imagens PGM.
 * Le uma imagem PGM do arquivo e carrega toda ela na memoria para processamento.
 * Funciona com arquivos PGM em formato texto (P2) e binario (P5), lida com
 * comentarios no cabecalho e organiza todos os pixels numa matriz bidimensional.
 * Le as informacoes essenciais: dimensoes, valor maximo de cinza e todos os pixels.
 * Retorna a imagem carregada completamente ou NULL se algo der errado.
 * ESTRUTURA DE DADOS: Matriz 2D (pixels[altura][largura]) alocada dinamicamente
 * para representacao intuitiva da imagem com acesso pixels[linha][coluna].
 */

#include "proc_imagens.h"

ImagemPGM *carregar_imagem_pgm(const char *nome_arquivo)
{
    FILE *arquivo = fopen(nome_arquivo, "rb");
    if (!arquivo)
    {
        printf("Erro: nao foi possivel abrir o arquivo '%s'\n", nome_arquivo);
        return NULL;
    }
    ImagemPGM *imagem = malloc(sizeof(ImagemPGM));
    if (!imagem)
    {
        printf("Erro: Falha ao alocar memoria para estrutura da imagem\n");
        fclose(arquivo);
        return NULL;
    }
    // Le o formato do arquivo PGM
    if (fscanf(arquivo, "%s", imagem->formato) != 1)
    {
        printf("Erro: formato invalido\n");
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    // Valida se e PGM suportado (P2 ASCII ou P5 binario)
    if (strcmp(imagem->formato, "P2") != 0 && strcmp(imagem->formato, "P5") != 0)
    {
        printf("Erro: formato nao suportado '%s'\n", imagem->formato);
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    // Processa comentarios e espacos em branco do cabecalho
    char c;
    while (1)
    {
        while ((c = fgetc(arquivo)) == ' ' || c == '\t' || c == '\n' || c == '\r')
        {
            if (c == EOF)
                break;
        }

        if (c == EOF)
            break;

        if (c == '#')
        {
            while ((c = fgetc(arquivo)) != '\n' && c != EOF)
                ;
            if (c == EOF)
                break;
        }
        else
        {
            ungetc(c, arquivo);
            break;
        }
    }
    // Le dimensoes da imagem e valor maximo de cinza
    if (fscanf(arquivo, "%d %d", &imagem->largura, &imagem->altura) != 2)
    {
        printf("Erro: dimensoes invalidas\n");
        free(imagem);
        fclose(arquivo);
        return NULL;
    }

    if (imagem->largura <= 0 || imagem->altura <= 0)
    {
        printf("ERRO: Dimensoes invalidas\n");
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    /* Verifica limites razoaveis para prevenir overflow/alocacao excessiva */
    if (imagem->largura > 100000 || imagem->altura > 100000)
    {
        printf("ERRO: Dimensoes muito grandes (max: 100000x100000)\n");
        printf("      Imagem: %dx%d\n", imagem->largura, imagem->altura);
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    /* Verifica se multiplicacao nao causara overflow */
    if ((size_t)imagem->largura * (size_t)imagem->altura > 100000000)
    {
        printf("ERRO: Imagem muito grande (max: 100 megapixels)\n");
        printf("      Imagem: %dx%d\n",
               imagem->largura, imagem->altura);
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    if (fscanf(arquivo, "%d", &imagem->max_cinza) != 1)
    {
        printf("ERRO: Valor maximo de cinza invalido\n");
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    if (imagem->max_cinza <= 0 || imagem->max_cinza > 65535)
    {
        printf("ERRO: Valor maximo deve estar entre 1 e 65535 (valor=%d)\n",
               imagem->max_cinza);
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    // Aloca matriz bidimensional para armazenar os pixels
    size_t memoria_total = (size_t)imagem->altura * sizeof(int *) +
                           (size_t)imagem->altura * (size_t)imagem->largura * sizeof(int);
    imagem->pixels = malloc((size_t)imagem->altura * sizeof(int *));
    if (!imagem->pixels)
    {
        printf("ERRO: Sem memoria para imagem %dx%d\n",
               imagem->largura, imagem->altura);
        printf("      Memoria necessaria: %.2f MB\n",
               memoria_total / (1024.0 * 1024.0));
        free(imagem);
        fclose(arquivo);
        return NULL;
    }
    for (int i = 0; i < imagem->altura; i++)
    {
        imagem->pixels[i] = malloc((size_t)imagem->largura * sizeof(int));
        if (!imagem->pixels[i])
        {
            printf("ERRO: Falha ao alocar memoria para linha %d de %d\n",
                   i + 1, imagem->altura);
            printf("      Largura solicitada: %d pixels\n",
                   imagem->largura);
            // Libera o que ja foi alocado
            for (int j = 0; j < i; j++)
            {
                free(imagem->pixels[j]);
            }
            free(imagem->pixels);
            free(imagem);
            fclose(arquivo);
            return NULL;
        }
    }
    // Le matriz de pixels - suporta P2 (ASCII) e P5 (binario)
    if (strcmp(imagem->formato, "P5") == 0)
    {
        // Formato P5: Leitura binaria
        // Pula o ultimo caractere de espaco/newline apos o cabecalho
        fgetc(arquivo);
        for (int i = 0; i < imagem->altura; i++)
        {
            for (int j = 0; j < imagem->largura; j++)
            {
                unsigned char pixel_byte;
                if (fread(&pixel_byte, 1, 1, arquivo) != 1)
                {
                    printf("ERRO: Falha ao ler pixel binario [%d][%d]\n", i, j);
                    liberar_imagem(imagem);
                    fclose(arquivo);
                    return NULL;
                }
                imagem->pixels[i][j] = pixel_byte;
            }
        }
    }
    else
    {
        // Formato P2: Leitura ASCII
        for (int i = 0; i < imagem->altura; i++)
        {
            for (int j = 0; j < imagem->largura; j++)
            {
                if (fscanf(arquivo, "%d", &imagem->pixels[i][j]) != 1)
                {
                    printf("ERRO: Falha ao ler pixel [%d][%d]\n", i, j);
                    liberar_imagem(imagem);
                    fclose(arquivo);
                    return NULL;
                }
            }
        }
    }
    fclose(arquivo);
    return imagem;
}

/*
 * Salva imagem em formato PGM (P2 ASCII) na pasta output.
 * Formata pixels com 10 valores por linha para melhor legibilidade.
 * RETORNO: 1 em caso de sucesso, 0 em caso de falha.
 */
int salvar_imagem_pgm(ImagemPGM *imagem, const char *nome_arquivo)
{
    char caminho_completo[512];
    snprintf(caminho_completo, sizeof(caminho_completo), "output/%s", nome_arquivo);
    FILE *arquivo = fopen(caminho_completo, "wb");
    if (!arquivo)
    {
        printf("Erro: Nao foi possivel criar o arquivo '%s'\n", caminho_completo);
        return 0;
    }
    /* Escreve cabecalho PGM formato P2 */
    fprintf(arquivo, "P2\n");
    fprintf(arquivo, "# Imagem gerada pelo sistema de gerenciamento\n");
    fprintf(arquivo, "%d %d\n", imagem->largura, imagem->altura);
    fprintf(arquivo, "%d\n", imagem->max_cinza);
    /* Escreve pixels com formatacao legivel (10 por linha) */
    for (int i = 0; i < imagem->altura; i++)
    {
        for (int j = 0; j < imagem->largura; j++)
        {
            int valor_pixel = imagem->pixels[i][j];
            
            if (valor_pixel == 0 || valor_pixel == 1)
            {
                valor_pixel = (valor_pixel == 1) ? 255 : 0;
            }
            
            fprintf(arquivo, "%d ", valor_pixel);
            if ((j + 1) % 10 == 0)
                fprintf(arquivo, "\n");
        }
        fprintf(arquivo, "\n");
    }
    fclose(arquivo);
    return 1;
}

/*
 * Aplica limiarizacao binaria global transformando imagem em apenas 2 tons.
 * Compara cada pixel com um valor escalar (limiar): pixel > limiar vira 1 (branco),
 * caso contrario vira 0 (preto). Reduz drasticamente o espaco de valores, facilitando
 * compressao RLE posterior. Usa loops aninhados sobre matriz 2D para clareza.
 */
void aplicar_limiarizacao(ImagemPGM *imagem, int limiar)
{
    for (int i = 0; i < imagem->altura; i++)
    {
        for (int j = 0; j < imagem->largura; j++)
        {
            // Aplica limiarizacao binaria ESTRITA:
            // Apos limiarizacao, pixel DEVE ser 0 ou 1 (conforme restricao 2)
            // Se pixel > limiar, vira 1 (branco)
            // Caso contrario, vira 0 (preto)
            if (imagem->pixels[i][j] > limiar)
            {
                imagem->pixels[i][j] = 1; // Branco binario
            }
            else
            {
                imagem->pixels[i][j] = 0; // Preto binario
            }
        }
    }
}

/*
 * Comprime imagem binaria usando RLE (Run-Length Encoding) sem perdas.
 * Conta sequencias de pixels repetidos ao invés de armazenar cada pixel individualmente.
 * Exemplo: [0,0,0,1,1,0,0,0,0] vira [primeiro=0, lista=[3,2,4]].
 * ALGORITMO: Percorre matriz 2D linha por linha, alternando entre 0 e 1, contando repeticoes.
 * IMPLEMENTACAO: Usa LISTA ENCADEADA DINAMICA (conforme requisito do professor).
 * NAO USA realloc nem vetor fixo - apenas insercoes O(1) no final da lista.
 * EFICIENCIA: Muito eficaz para imagens com areas uniformes (reducao de 30-90%).
 * RETORNO: Estrutura DadosComprimidos alocada ou NULL em caso de erro.
 */
DadosComprimidos *comprimir_rle(ImagemPGM *imagem)
{
    DadosComprimidos *dados = malloc(sizeof(DadosComprimidos));
    if (!dados)
    {
        printf("Erro: Falha ao alocar memoria para estrutura de compressao\n");
        return NULL;
    }

    /* Inicializa lista encadeada vazia */
    dados->cabeca = NULL;
    dados->cauda = NULL;
    dados->num_sequencias = 0;
    // VALIDACAO CRITICA: Garante que imagem esta binarizada (apenas 0 e 1)
    // Requisito: "Garantir que nao existam valores fora de {0,1} antes da compressao"
    for (int i = 0; i < imagem->altura; i++)
    {
        for (int j = 0; j < imagem->largura; j++)
        {
            if (imagem->pixels[i][j] != 0 && imagem->pixels[i][j] != 1)
            {
                printf("ERRO CRITICO: Pixel [%d][%d] = %d nao e binario!\n",
                       i, j, imagem->pixels[i][j]);
                printf("A imagem deve estar binarizada (valores 0 ou 1) antes da compressao.\n");
                free(dados);
                return NULL;
            }
        }
    }
    int total_pixels = imagem->largura * imagem->altura;
    /* Verifica se o calculo de pixels nao causou overflow */
    if (total_pixels <= 0 || (size_t)total_pixels != ((size_t)imagem->largura * (size_t)imagem->altura))
    {
        printf("ERRO: Overflow ao calcular total de pixels\n");
        free(dados);
        return NULL;
    }

    /* INICIO DO ALGORITMO RLE COM LISTA ENCADEADA */
    // Lineariza a matriz e inicia compressao RLE
    // Como a imagem ja esta binarizada (0 e 1), nao precisa converter
    int pixel_atual = imagem->pixels[0][0]; // Ja e 0 ou 1
    dados->primeiro_pixel = pixel_atual;
    int contador = 1;
    // Varre a matriz de pixels linearmente (linha por linha)
    for (int i = 0; i < imagem->altura; i++)
    {
        for (int j = 0; j < imagem->largura; j++)
        {
            if (i == 0 && j == 0)
                continue;
            int pixel = imagem->pixels[i][j]; // Ja e 0 ou 1 apos limiarizacao

            // Se o pixel atual for igual ao que estamos contando, incrementa o contador
            if (pixel == pixel_atual)
            {
                contador++;
            }
            else
            {
                /* A sequencia terminou. Cria novo no e adiciona no final da lista.
                 * LISTA ENCADEADA: Insercao O(1) no final usando ponteiro cauda.
                 * NAO USA realloc - cada no e alocado independentemente. */
                NoSequencia *novo_no = malloc(sizeof(NoSequencia));
                if (!novo_no)
                {
                    printf("ERRO CRITICO: Sem memoria para criar no da lista RLE!\n");
                    /* Libera lista encadeada ja construida */
                    NoSequencia *atual = dados->cabeca;
                    while (atual)
                    {
                        NoSequencia *temp = atual;
                        atual = atual->prox;
                        free(temp);
                    }
                    free(dados);
                    return NULL;
                }

                /* Preenche novo no com tamanho da sequencia */
                novo_no->tamanho = contador;
                novo_no->prox = NULL;

                /* Adiciona no final da lista (insercao O(1)) */
                if (dados->cauda == NULL)
                {
                    /* Lista vazia: primeiro no */
                    dados->cabeca = novo_no;
                    dados->cauda = novo_no;
                }
                else
                {
                    /* Adiciona no final mantendo ponteiro cauda atualizado */
                    dados->cauda->prox = novo_no;
                    dados->cauda = novo_no;
                }
                dados->num_sequencias++;

                /* Inicia uma nova contagem para a nova cor de pixel */
                pixel_atual = pixel;
                contador = 1;
            }
        }
    }

    /* Adiciona a ultima sequencia a lista encadeada */
    NoSequencia *ultimo_no = malloc(sizeof(NoSequencia));
    if (!ultimo_no)
    {
        printf("ERRO: Sem memoria para ultimo no da lista RLE!\n");
        /* Libera lista encadeada ja construida */
        NoSequencia *atual = dados->cabeca;
        while (atual)
        {
            NoSequencia *temp = atual;
            atual = atual->prox;
            free(temp);
        }
        free(dados);
        return NULL;
    }

    ultimo_no->tamanho = contador;
    ultimo_no->prox = NULL;

    /* Adiciona ultimo no no final da lista */
    if (dados->cauda == NULL)
    {
        /* Lista estava vazia (imagem de pixel unico) */
        dados->cabeca = ultimo_no;
        dados->cauda = ultimo_no;
    }
    else
    {
        dados->cauda->prox = ultimo_no;
        dados->cauda = ultimo_no;
    }
    dados->num_sequencias++;

    /* COMPRESSAO CONCLUIDA: Lista encadeada construida com sucesso!
     * NAO USOU realloc nem vetor fixo - apenas alocacoes dinamicas independentes.
     * Cada no foi adicionado em O(1) no final da lista usando ponteiro cauda. */

    return dados;
}

/*
 * Faz o caminho contrario da compressao: reconstroi a imagem original dos dados RLE.
 * Pega as sequencias de numeros e vai alternando entre 0 (preto) e 1 (branco)
 * conforme o primeiro pixel gravado, preenchendo a matriz nas dimensoes certas.
 * E como montar um quebra-cabeca seguindo as instrucoes de quantos pixels
 * de cada cor colocar em sequencia ate formar a imagem completa novamente.
 * É a operação inversa da compressão, reconstruindo o fluxo de pixels original.
 * RECONSTRUÇÃO: Converte sequencia linear RLE de volta para matriz 2D alocada
 * dinamicamente (pixels[altura][largura]) preenchendo linha por linha.
 */
int **descomprimir_rle(DadosComprimidos *dados, int largura, int altura)
{
    /* Valida dimensoes antes de alocar */
    if (largura <= 0 || altura <= 0 || largura > 100000 || altura > 100000)
    {
        printf("ERRO: Dimensoes invalidas para descompressao: %dx%d\n", largura, altura);
        return NULL;
    }
    if ((size_t)largura * (size_t)altura > 100000000)
    {
        printf("ERRO: Imagem muito grande para descomprimir\n");
        return NULL;
    }
    int **pixels = malloc((size_t)altura * sizeof(int *));
    if (!pixels)
    {
        printf("ERRO: Sem memoria para descomprimir imagem %dx%d\n", largura, altura);
        return NULL;
    }
    for (int i = 0; i < altura; i++)
    {
        pixels[i] = malloc((size_t)largura * sizeof(int));
        if (!pixels[i])
        {
            printf("ERRO: Sem memoria para linha %d/%d\n", i + 1, altura);
            // Libera o que ja foi alocado
            for (int j = 0; j < i; j++)
            {
                free(pixels[j]);
            }
            free(pixels);
            return NULL;
        }
    }
    int pixel_atual = dados->primeiro_pixel;
    int pos_i = 0, pos_j = 0;
    int total_pixels = largura * altura;
    int pixels_escritos = 0;

    /* Itera sobre a lista encadeada de sequencias RLE */
    NoSequencia *no_atual = dados->cabeca;
    int seq = 0;

    while (no_atual != NULL)
    {
        int tamanho_seq = no_atual->tamanho;

        // VALIDACAO CRITICA: Previne buffer overflow
        if (pixels_escritos + tamanho_seq > total_pixels)
        {
            printf("ERRO CRITICO: Dados RLE corrompidos - sequencia %d excede limites da imagem\n", seq);
            printf("  Pixels escritos: %d, Tamanho sequencia: %d, Total pixels: %d\n",
                   pixels_escritos, tamanho_seq, total_pixels);
            // Libera memoria alocada
            for (int i = 0; i < altura; i++)
            {
                free(pixels[i]);
            }
            free(pixels);
            return NULL;
        }

        // Escreve o valor do pixel atual 'tamanho_seq' vezes
        for (int k = 0; k < tamanho_seq; k++)
        {
            // VALIDACAO ADICIONAL: bounds check duplo antes de escrever
            if (pos_i >= altura || pos_j >= largura)
            {
                printf("ERRO: Indices fora dos limites: [%d][%d] (max: [%d][%d])\n",
                       pos_i, pos_j, altura - 1, largura - 1);
                for (int i = 0; i < altura; i++)
                {
                    free(pixels[i]);
                }
                free(pixels);
                return NULL;
            }

            pixels[pos_i][pos_j] = pixel_atual;
            pixels_escritos++;

            pos_j++;
            if (pos_j >= largura)
            {
                pos_j = 0;
                pos_i++;
            }
        }

        pixel_atual = (pixel_atual == 0) ? 1 : 0;

        /* Avanca para proximo no da lista encadeada */
        no_atual = no_atual->prox;
        seq++;
    }

    // VALIDACAO FINAL: Verifica se todos os pixels foram preenchidos
    if (pixels_escritos != total_pixels)
    {
        printf("AVISO: Descompressao incompleta - escritos %d de %d pixels\n",
               pixels_escritos, total_pixels);
    }

    return pixels;
}

/*
 * Reconstroi uma aproximacao da imagem original a partir de multiplas versoes.
 * Pega varias versoes binarizadas da mesma imagem (com limiares diferentes)
 * e calcula a media de cada pixel entre todas as versoes.
 * O resultado e uma imagem em tons de cinza que se parece com a original!
 * Quanto mais versoes usar, melhor fica a aproximacao da imagem original.
 * ALGORITMO: Soma pixel a pixel todas as matrizes 2D e divide pelo numero
 * de versoes, gerando nova matriz 2D com valores medios (reconstrucao).
 */
ImagemPGM *criar_imagem_media(ImagemPGM **imagens, int num_imagens)
{
    if (num_imagens == 0)
        return NULL;

    ImagemPGM *media = malloc(sizeof(ImagemPGM));
    if (!media)
    {
        printf("Erro: Falha ao alocar memoria para estrutura da imagem media\n");
        return NULL;
    }

    strcpy(media->formato, "P2");
    media->largura = imagens[0]->largura;
    media->altura = imagens[0]->altura;
    media->max_cinza = imagens[0]->max_cinza;

    // Aloca matriz para imagem media
    media->pixels = malloc((size_t)media->altura * sizeof(int *));
    if (!media->pixels)
    {
        printf("Erro: Falha ao alocar memoria para matriz de pixels da imagem media\n");
        free(media);
        return NULL;
    }

    for (int i = 0; i < media->altura; i++)
    {
        media->pixels[i] = malloc((size_t)media->largura * sizeof(int));
        if (!media->pixels[i])
        {
            printf("Erro: Falha ao alocar memoria para linha %d da imagem media\n", i);
            // Libera o que ja foi alocado
            for (int j = 0; j < i; j++)
            {
                free(media->pixels[j]);
            }
            free(media->pixels);
            free(media);
            return NULL;
        }
    }

    for (int i = 0; i < media->altura; i++)
    {
        for (int j = 0; j < media->largura; j++)
        {
            int soma = 0;
            for (int k = 0; k < num_imagens; k++)
            {
                int valor = imagens[k]->pixels[i][j];
                if (valor == 0 || valor == 1)
                {
                    valor = (valor == 1) ? 255 : 0;
                }
                soma += valor;
            }
            media->pixels[i][j] = soma / num_imagens;
        }
    }

    return media;
} /*
   * Limpa toda a memoria que foi alocada para guardar uma imagem.
   * Libera primeiro cada linha da matriz de pixels, depois a matriz inteira,
   * e por fim a estrutura da imagem. Sempre verifica se os ponteiros existem
   * antes de liberar para evitar crashes. Funcao essencial para nao vazar memoria.
   */
void liberar_imagem(ImagemPGM *imagem)
{
    if (!imagem)
        return;

    if (imagem->pixels)
    {
        for (int i = 0; i < imagem->altura; i++)
        {
            free(imagem->pixels[i]);
        }
        free(imagem->pixels);
    }
    free(imagem);
}

/*
 * Limpa a memoria usada pelos dados comprimidos RLE.
 * Libera TODA a lista encadeada de sequencias (percorre e libera cada no)
 * e depois a estrutura principal. Essencial para evitar vazamento de memoria.
 * LISTA ENCADEADA: Deve percorrer todos os nos liberando um por um.
 * Sempre chamada depois que termina de usar os dados comprimidos.
 */
void liberar_dados_comprimidos(DadosComprimidos *dados)
{
    if (!dados)
        return;

    /* Libera toda a lista encadeada percorrendo no por no */
    NoSequencia *no_atual = dados->cabeca;
    while (no_atual != NULL)
    {
        NoSequencia *proximo = no_atual->prox; /* Salva proximo antes de liberar */
        free(no_atual);                        /* Libera no atual */
        no_atual = proximo;                    /* Avanca para proximo */
    }

    /* Libera estrutura principal */
    free(dados);
}

/*
 * Mostra na tela informacoes uteis sobre uma imagem carregada.
 * Exibe o formato PGM, tamanho (largura x altura), valor maximo dos pixels
 * e quantos pixels tem no total. Muito util para conferir se carregou direito
 * e para debug quando algo nao esta funcionando como esperado.
 */
void imprimir_info_imagem(ImagemPGM *imagem)
{
    if (!imagem)
    {
        printf("Imagem invalida\n");
        return;
    }

    printf("\nInformacoes da Imagem\n");
    printf("Formato: %s\n", imagem->formato);
    printf("Dimensoes: %d x %d pixels\n", imagem->largura, imagem->altura);
    printf("Valor maximo: %d\n", imagem->max_cinza);
    printf("Total de pixels: %d\n", imagem->largura * imagem->altura);
    printf("\n");
}