/*
 * MODULO: banco.c
 * RESPONSABILIDADE: Gerenciamento do banco de dados de imagens.
 * Usa Arvore-B (btree.c) para indexacao com busca eficiente O(log n).
 * Armazena imagens comprimidas em arquivo de dados binario (banco.dat).
 * Indices gerenciados pela Arvore-B em arquivo separado (btree.idx).
 * Este modulo e responsavel apenas pelo arquivo de dados, delegando indices para btree.c.
 */
#include "banco.h"
#include <inttypes.h>

/*
 * Macro portavel para printf de long long entre Windows e Linux/Mac
 * Usa PRId64 do inttypes.h que e padrao C99 e funciona em todas plataformas
 */
#define PRI_LONG_LONG PRId64

/*
 * Inicializa o banco de dados abrindo o arquivo de dados.
 * A Arvore-B e inicializada separadamente pela interface (BTree_Inicializar).
 * FLUXO:
 *   1. Tenta abrir banco.dat existente em modo leitura/escrita (rb+)
 *   2. Se nao existe, cria arquivo novo vazio (wb+)
 *   3. Aloca estrutura BancoDados e associa arquivo aberto
 * RETORNO: Ponteiro para BancoDados inicializado ou NULL se erro
 */
BancoDados *inicializar_banco()
{
    BancoDados *banco = malloc(sizeof(BancoDados));
    if (!banco)
    {
        fprintf(stderr, "Erro ao alocar memoria para banco!\n");
        return NULL;
    }

    banco->arquivo_dados = fopen(ARQUIVO_DADOS, "rb+");
    if (!banco->arquivo_dados)
    {
        // Arquivo nao existe, cria novo
        banco->arquivo_dados = fopen(ARQUIVO_DADOS, "wb+");
        if (!banco->arquivo_dados)
        {
            fprintf(stderr, "Erro ao criar arquivo de dados!\n");
            free(banco);
            return NULL;
        }
        printf("Arquivo de dados criado: %s\n", ARQUIVO_DADOS);
    }

    printf("Banco de dados inicializado com sucesso\n");
    return banco;
}

/*
 * Fecha o banco de dados liberando recursos de forma segura.
 * Arvore-B e finalizada separadamente (BTree_Finalizar).
 * FLUXO:
 *   1. Fecha arquivo de dados (flush automatico)
 *   2. Libera estrutura BancoDados
 * Importante chamar antes de encerrar programa!
 */
void fechar_banco(BancoDados *banco)
{
    if (!banco)
        return;

    if (banco->arquivo_dados)
        fclose(banco->arquivo_dados);

    free(banco);
    printf("Banco de dados fechado com seguranca\n");
}

/*
 * Insere uma imagem no banco de dados.
 * Le imagem PGM, aplica limiarizacao, comprime com RLE e salva.
 * Registra na Arvore-B o offset onde foi salva.
 */
int inserir_imagem(BancoDados *banco, const char *nome_arquivo, const char *nome_imagem, int limiar)
{
    if (!banco || !banco->arquivo_dados)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return 0;
    }

    /*
     * VERIFICACAO DE DUPLICATA: Verifica ANTES de processar
     * Se ja existe imagem com mesmo nome E mesmo limiar, pula insercao
     */
    ChaveComposta chave_temp;
    strncpy(chave_temp.nome, nome_imagem, 255);
    chave_temp.nome[255] = '\0';
    chave_temp.limiar = limiar;

    long long offset_existente;
    if (BTree_Buscar(chave_temp, &offset_existente))
    {
        printf("Imagem (%s, limiar=%d) ja existe. Operacao cancelada.\n", nome_imagem, limiar);
        return 0; // Retorna 0 indicando que nao inseriu (ja existe)
    }
    char caminho[512];
    snprintf(caminho, sizeof(caminho), "data/%s", nome_arquivo);
    ImagemPGM *imagem = carregar_imagem_pgm(caminho);
    if (!imagem)
    {
        fprintf(stderr, "Erro ao carregar imagem: %s\n", caminho);
        return 0;
    }
    printf("Imagem: %dx%d pixels | Limiar: %d\n",
           imagem->largura, imagem->altura, limiar);
    aplicar_limiarizacao(imagem, limiar);
    DadosComprimidos *comprimido = comprimir_rle(imagem);
    if (!comprimido)
    {
        fprintf(stderr, "Erro ao comprimir imagem!\n");
        liberar_imagem(imagem);
        return 0;
    }
    if (fseek(banco->arquivo_dados, 0, SEEK_END) != 0)
    {
        fprintf(stderr, "Erro ao posicionar no arquivo de dados!\n");
        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem);
        return 0;
    }
    long long offset = ftell(banco->arquivo_dados);
    if (offset < 0)
    {
        fprintf(stderr, "Erro ao obter posicao no arquivo!\n");
        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem);
        return 0;
    }
    size_t escritas = 0;
    escritas += fwrite(&imagem->largura, sizeof(int), 1, banco->arquivo_dados);
    escritas += fwrite(&imagem->altura, sizeof(int), 1, banco->arquivo_dados);
    escritas += fwrite(&imagem->max_cinza, sizeof(int), 1, banco->arquivo_dados);
    escritas += fwrite(&comprimido->primeiro_pixel, sizeof(int), 1, banco->arquivo_dados);
    escritas += fwrite(&comprimido->num_sequencias, sizeof(int), 1, banco->arquivo_dados);

    if (escritas != 5)
    {
        fprintf(stderr, "Erro ao escrever metadados no arquivo!\n");
        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem);
        return 0;
    }

    /* Converte lista encadeada para array temporario para gravacao em disco */
    int *array_temp = malloc(comprimido->num_sequencias * sizeof(int));
    if (!array_temp)
    {
        fprintf(stderr, "Erro ao alocar memoria para escrita das sequencias!\n");
        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem);
        return 0;
    }

    /* Percorre lista encadeada copiando valores para array */
    NoSequencia *no_atual = comprimido->cabeca;
    int idx = 0;
    while (no_atual != NULL && idx < comprimido->num_sequencias)
    {
        array_temp[idx++] = no_atual->tamanho;
        no_atual = no_atual->prox;
    }

    /* Escreve array no arquivo */
    size_t seqs_escritas = fwrite(array_temp, sizeof(int), comprimido->num_sequencias, banco->arquivo_dados);
    free(array_temp); /* Libera array temporario */

    if (seqs_escritas != (size_t)comprimido->num_sequencias)
    {
        fprintf(stderr, "Erro ao escrever sequencias RLE no arquivo!\n");
        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem);
        return 0;
    }
    if (fflush(banco->arquivo_dados) != 0)
    {
        fprintf(stderr, "Erro ao sincronizar arquivo com disco!\n");
        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem);
        return 0;
    }

    ChaveComposta chave;
    strncpy(chave.nome, nome_imagem, 255);
    chave.nome[255] = '\0';
    chave.limiar = limiar;
    BTree_Inserir(chave, offset);
    printf("Imagem salva: (%s, limiar=%d)\n", nome_imagem, limiar);
    liberar_dados_comprimidos(comprimido);
    liberar_imagem(imagem);
    return 1;
}

/*
 * Insere uma imagem PGM com multiplos limiares.
 * REQUISITO DO TRABALHO 2: permite salvar multiplas versoes binarizadas
 * de uma unica imagem PGM com diferentes limiares de uma so vez.
 * Facilita criacao de bancos de dados maiores para testes.
 */
int inserir_imagem_multiplos_limiares(BancoDados *banco, const char *nome_arquivo, const char *nome_imagem, int *limiares, int num_limiares)
{
    if (!banco || !banco->arquivo_dados)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return 0;
    }

    if (num_limiares <= 0)
    {
        fprintf(stderr, "Numero de limiares deve ser maior que zero!\n");
        return 0;
    }

    /* OTIMIZACAO: Carrega imagem uma unica vez (em vez de carregar N vezes) */
    char caminho[512];
    snprintf(caminho, sizeof(caminho), "data/%s", nome_arquivo);
    ImagemPGM *imagem_original = carregar_imagem_pgm(caminho);
    if (!imagem_original)
    {
        fprintf(stderr, "Erro ao carregar imagem: %s\n", caminho);
        return 0;
    }
    printf("\nInserindo '%s' com %d limiares...\n", nome_imagem, num_limiares);
    printf("Imagem: %dx%d pixels\n", imagem_original->largura, imagem_original->altura);
    int sucesso = 0;
    int pulados = 0;
    for (int i = 0; i < num_limiares; i++)
    {
        printf("\n[%d/%d] Processando limiar %d...\n", i + 1, num_limiares, limiares[i]);
        /* Verificacao de duplicata antes de processar */
        ChaveComposta chave_verif;
        strncpy(chave_verif.nome, nome_imagem, 255);
        chave_verif.nome[255] = '\0';
        chave_verif.limiar = limiares[i];
        long long offset_temp;
        if (BTree_Buscar(chave_verif, &offset_temp))
        {
            printf("Imagem (%s, limiar=%d) ja existe. Pulando.\n", nome_imagem, limiares[i]);
            pulados++;
            continue;
        }

        /* Cria copia da imagem original para processar (nao modifica original) */
        ImagemPGM *imagem_copia = malloc(sizeof(ImagemPGM));
        if (!imagem_copia)
        {
            fprintf(stderr, "Erro ao alocar memoria para copia!\n");
            continue;
        }

        strcpy(imagem_copia->formato, imagem_original->formato);
        imagem_copia->largura = imagem_original->largura;
        imagem_copia->altura = imagem_original->altura;
        imagem_copia->max_cinza = imagem_original->max_cinza;

        /* Aloca e copia pixels */
        imagem_copia->pixels = malloc(imagem_copia->altura * sizeof(int *));
        if (!imagem_copia->pixels)
        {
            fprintf(stderr, "Erro ao alocar pixels!\n");
            free(imagem_copia);
            continue;
        }

        int copia_ok = 1;
        for (int linha = 0; linha < imagem_copia->altura; linha++)
        {
            imagem_copia->pixels[linha] = malloc(imagem_copia->largura * sizeof(int));
            if (!imagem_copia->pixels[linha])
            {
                for (int k = 0; k < linha; k++)
                    free(imagem_copia->pixels[k]);
                free(imagem_copia->pixels);
                free(imagem_copia);
                copia_ok = 0;
                break;
            }
            memcpy(imagem_copia->pixels[linha], imagem_original->pixels[linha], imagem_copia->largura * sizeof(int));
        }

        if (!copia_ok)
        {
            fprintf(stderr, "Erro ao copiar pixels!\n");
            continue;
        }

        /* Aplica limiarizacao na copia */
        aplicar_limiarizacao(imagem_copia, limiares[i]);

        /* Comprime */
        DadosComprimidos *comprimido = comprimir_rle(imagem_copia);
        if (!comprimido)
        {
            fprintf(stderr, "Erro ao comprimir!\n");
            liberar_imagem(imagem_copia);
            continue;
        }

        /* Escreve no banco */
        if (fseek(banco->arquivo_dados, 0, SEEK_END) != 0)
        {
            fprintf(stderr, "Erro ao posicionar no arquivo!\n");
            liberar_dados_comprimidos(comprimido);
            liberar_imagem(imagem_copia);
            continue;
        }

        long long offset = ftell(banco->arquivo_dados);
        if (offset < 0)
        {
            fprintf(stderr, "Erro ao obter posicao!\n");
            liberar_dados_comprimidos(comprimido);
            liberar_imagem(imagem_copia);
            continue;
        }

        size_t escritas = 0;
        escritas += fwrite(&imagem_copia->largura, sizeof(int), 1, banco->arquivo_dados);
        escritas += fwrite(&imagem_copia->altura, sizeof(int), 1, banco->arquivo_dados);
        escritas += fwrite(&imagem_copia->max_cinza, sizeof(int), 1, banco->arquivo_dados);
        escritas += fwrite(&comprimido->primeiro_pixel, sizeof(int), 1, banco->arquivo_dados);
        escritas += fwrite(&comprimido->num_sequencias, sizeof(int), 1, banco->arquivo_dados);

        if (escritas != 5)
        {
            fprintf(stderr, "Erro ao escrever metadados!\n");
            liberar_dados_comprimidos(comprimido);
            liberar_imagem(imagem_copia);
            continue;
        }

        /* Converte lista encadeada para array temporario para gravacao */
        int *array_temp = malloc(comprimido->num_sequencias * sizeof(int));
        if (!array_temp)
        {
            fprintf(stderr, "Erro ao alocar memoria temporaria!\n");
            liberar_dados_comprimidos(comprimido);
            liberar_imagem(imagem_copia);
            continue;
        }

        /* Percorre lista encadeada copiando valores para array */
        NoSequencia *no_atual = comprimido->cabeca;
        int idx = 0;
        while (no_atual != NULL && idx < comprimido->num_sequencias)
        {
            array_temp[idx++] = no_atual->tamanho;
            no_atual = no_atual->prox;
        }

        /* Escreve array no arquivo */
        size_t seqs_escritas = fwrite(array_temp, sizeof(int), comprimido->num_sequencias, banco->arquivo_dados);
        free(array_temp); /* Libera array temporario */

        if (seqs_escritas != (size_t)comprimido->num_sequencias)
        {
            fprintf(stderr, "Erro ao escrever sequencias RLE!\n");
            liberar_dados_comprimidos(comprimido);
            liberar_imagem(imagem_copia);
            continue;
        }

        if (fflush(banco->arquivo_dados) != 0)
        {
            fprintf(stderr, "Erro ao sincronizar arquivo!\n");
            liberar_dados_comprimidos(comprimido);
            liberar_imagem(imagem_copia);
            continue;
        }

        /* Insere na Arvore-B */
        ChaveComposta chave;
        strncpy(chave.nome, nome_imagem, 255);
        chave.nome[255] = '\0';
        chave.limiar = limiares[i];

        BTree_Inserir(chave, offset);

        printf("Imagem salva: (%s, limiar=%d)\n", nome_imagem, limiares[i]);

        liberar_dados_comprimidos(comprimido);
        liberar_imagem(imagem_copia);
        sucesso++;
    }

    /* Libera imagem original apos processar todos os limiares */
    liberar_imagem(imagem_original);

    printf("\n===========================================================================\n");
    printf("                          RESUMO DA OPERACAO                              \n");
    printf("===========================================================================\n");
    printf("\n%d imagem(s) inserida(s) com sucesso\n", sucesso);
    if (pulados > 0)
        printf("%d duplicata(s) ignorada(s)\n", pulados);
    if (sucesso + pulados < num_limiares)
        printf("%d erro(s)\n", num_limiares - sucesso - pulados);
    printf("\n===========================================================================\n");

    return sucesso > 0; // Retorna sucesso se inseriu pelo menos 1
}

/*
 * Remove uma imagem do banco de dados.
 * IMPORTANTE: Remove apenas a CHAVE da Arvore-B (indice).
 * Os dados fisicos (pixels comprimidos) permanecem em banco.dat.
 * MOTIVO: Remocao fisica imediata seria lenta (reescrever arquivo inteiro).
 * SOLUCAO: Use compactar_banco() depois para liberar espaco em disco.
 * ANALOGIA: Como mover arquivo para lixeira - ainda ocupa espaco ate esvaziar.
 */
int remover_imagem(BancoDados *banco, const char *nome_imagem, int limiar)
{
    if (!banco)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return 0;
    }

    ChaveComposta chave;
    strncpy(chave.nome, nome_imagem, 255);
    chave.nome[255] = '\0';
    chave.limiar = limiar;

    long long offset;
    if (!BTree_Buscar(chave, &offset))
    {
        printf("Imagem (%s, limiar=%d) nao encontrada!\n", nome_imagem, limiar);
        return 0;
    }

    BTree_Remover(chave);

    printf("Imagem (%s, limiar=%d) removida do indice.\n", nome_imagem, limiar);
    printf("Use 'Compactar Banco' para liberar espaco em disco.\n");

    return 1;
}

/*
 * Recupera uma imagem do banco e salva como arquivo PGM.
 * Busca na Arvore-B, le do arquivo de dados, descomprime e salva.
 */
int recuperar_imagem(BancoDados *banco, const char *nome_imagem, int limiar, const char *nome_arquivo_saida)
{
    if (!banco || !banco->arquivo_dados)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return 0;
    }

    ChaveComposta chave;
    strncpy(chave.nome, nome_imagem, 255);
    chave.nome[255] = '\0';
    chave.limiar = limiar;

    long long offset;
    if (!BTree_Buscar(chave, &offset))
    {
        printf("Imagem (%s, limiar=%d) nao encontrada no banco!\n", nome_imagem, limiar);
        return 0;
    }

    // Busca bem-sucedida, recuperando dados

    fseek(banco->arquivo_dados, offset, SEEK_SET);

    int largura, altura, max_cinza;
    int primeiro_pixel, num_sequencias;

    if (fread(&largura, sizeof(int), 1, banco->arquivo_dados) != 1 ||
        fread(&altura, sizeof(int), 1, banco->arquivo_dados) != 1 ||
        fread(&max_cinza, sizeof(int), 1, banco->arquivo_dados) != 1 ||
        fread(&primeiro_pixel, sizeof(int), 1, banco->arquivo_dados) != 1 ||
        fread(&num_sequencias, sizeof(int), 1, banco->arquivo_dados) != 1)
    {
        fprintf(stderr, "Erro ao ler metadados do arquivo de dados!\n");
        return 0;
    }

    // Lendo dados comprimidos da imagem

    /* Le array de sequencias do arquivo e converte para lista encadeada */
    int *array_temp = malloc(num_sequencias * sizeof(int));
    if (!array_temp)
    {
        fprintf(stderr, "Erro ao alocar memoria temporaria!\n");
        return 0;
    }

    if (fread(array_temp, sizeof(int), num_sequencias, banco->arquivo_dados) != (size_t)num_sequencias)
    {
        fprintf(stderr, "Erro ao ler sequencias RLE do arquivo!\n");
        free(array_temp);
        return 0;
    }

    /* Converte array para lista encadeada */
    DadosComprimidos comprimido;
    comprimido.primeiro_pixel = primeiro_pixel;
    comprimido.num_sequencias = num_sequencias;
    comprimido.cabeca = NULL;
    comprimido.cauda = NULL;

    for (int i = 0; i < num_sequencias; i++)
    {
        NoSequencia *novo_no = malloc(sizeof(NoSequencia));
        if (!novo_no)
        {
            fprintf(stderr, "Erro ao criar no da lista!\n");
            /* Libera lista ja construida */
            NoSequencia *atual = comprimido.cabeca;
            while (atual)
            {
                NoSequencia *temp = atual;
                atual = atual->prox;
                free(temp);
            }
            free(array_temp);
            return 0;
        }

        novo_no->tamanho = array_temp[i];
        novo_no->prox = NULL;

        if (comprimido.cauda == NULL)
        {
            comprimido.cabeca = novo_no;
            comprimido.cauda = novo_no;
        }
        else
        {
            comprimido.cauda->prox = novo_no;
            comprimido.cauda = novo_no;
        }
    }

    free(array_temp); /* Libera array temporario */

    int **pixels = descomprimir_rle(&comprimido, largura, altura);

    /* Libera lista encadeada apos descompressao */
    NoSequencia *no_atual = comprimido.cabeca;
    while (no_atual)
    {
        NoSequencia *temp = no_atual;
        no_atual = no_atual->prox;
        free(temp);
    }

    if (!pixels)
    {
        fprintf(stderr, "Erro ao descomprimir imagem!\n");
        return 0;
    }

    /* MELHORIA: Aloca ImagemPGM dinamicamente para usar liberar_imagem() consistentemente */
    ImagemPGM *imagem_recuperada = malloc(sizeof(ImagemPGM));
    if (!imagem_recuperada)
    {
        fprintf(stderr, "Erro ao alocar memoria para imagem!\n");
        for (int i = 0; i < altura; i++)
            free(pixels[i]);
        free(pixels);
        return 0;
    }

    strcpy(imagem_recuperada->formato, "P2");
    imagem_recuperada->largura = largura;
    imagem_recuperada->altura = altura;
    imagem_recuperada->max_cinza = 255;
    imagem_recuperada->pixels = pixels;

    if (!salvar_imagem_pgm(imagem_recuperada, nome_arquivo_saida))
    {
        fprintf(stderr, "Erro ao salvar imagem!\n");
        liberar_imagem(imagem_recuperada); /* Codigo mais limpo e consistente */
        return 0;
    }

    printf("Imagem recuperada e salva em: output/%s\n", nome_arquivo_saida);

    liberar_imagem(imagem_recuperada); /* Usa funcao padrao ao inves de loops manuais */

    return 1;
}

/*
 * Coleta todos os registros usando percurso da Arvore-B.
 */
typedef struct
{
    ChaveComposta chave;
    long long offset;
} RegistroTemp;

static RegistroTemp *registros_temp = NULL;
static int num_registros_temp = 0;
static int capacidade_registros_temp = 0;

void coletar_para_listagem_recursivo(long long rrn, FILE *arqIndice)
{
    if (rrn == -1)
        return;

    /* IMPORTANTE: Nao usar fread diretamente! Usar lerPagina que trata virtualizacao */
    (void)arqIndice; /* Evita warning de parametro nao usado */

    PaginaB *p = lerPagina(rrn);
    if (!p)
    {
        return; /* Erro de leitura */
    }

    for (int i = 0; i < p->contadorChaves; i++)
    {
        if (!p->ehFolha)
        {
            coletar_para_listagem_recursivo(p->filhos[i], arqIndice);
        }

        if (num_registros_temp >= capacidade_registros_temp)
        {
            capacidade_registros_temp = capacidade_registros_temp == 0 ? 100 : capacidade_registros_temp * 2;
            RegistroTemp *novo_array = realloc(registros_temp, capacidade_registros_temp * sizeof(RegistroTemp));
            if (!novo_array)
            {
                fprintf(stderr, "Erro ao alocar memoria para registros temporarios!\n");
                free(p);
                return; /* Abandona coleta */
            }
            registros_temp = novo_array;
        }

        registros_temp[num_registros_temp].chave = p->chaves[i];
        registros_temp[num_registros_temp].offset = p->dados[i];
        num_registros_temp++;
    }

    if (!p->ehFolha)
    {
        coletar_para_listagem_recursivo(p->filhos[p->contadorChaves], arqIndice);
    }

    free(p);
} /*
   * Lista todas as imagens armazenadas no banco.
   * Usa percurso em ordem da Arvore-B.
   */
void listar_imagens(BancoDados *banco)
{
    if (!banco)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return;
    }

    /* Nao abre/fecha arquivo de indice redundantemente.
     * btree.c ja gerencia arquivoIndice global - abrir novamente causa risco */
    num_registros_temp = 0;
    capacidade_registros_temp = 0;
    registros_temp = NULL;

    long long raizAtual = BTree_ObterRRNRaiz();

    /* Usa arquivo de indice ja aberto em btree.c atraves de lerPagina() */
    FILE *arqIndice = NULL; /* Compatibilidade com assinatura da funcao recursiva */
    coletar_para_listagem_recursivo(raizAtual, arqIndice);

    if (num_registros_temp == 0)
    {
        printf("Nenhuma imagem no banco.\n");
        return;
    }

    printf("\n===========================================================================\n");
    printf("                       IMAGENS NO BANCO                                   \n");
    printf("===========================================================================\n");
    printf("\nTotal de imagens armazenadas: %d\n\n", num_registros_temp);
    printf("%-5s %-40s %-10s\n", "#", "Nome", "Limiar");
    printf("---------------------------------------------------------------------------\n");

    for (int i = 0; i < num_registros_temp; i++)
    {
        printf("%-5d %-40s %-10d\n",
               i + 1,
               registros_temp[i].chave.nome,
               registros_temp[i].chave.limiar);
    }

    if (registros_temp)
    {
        free(registros_temp);
        registros_temp = NULL;
    }
}

/*
 * Compacta o arquivo de dados removendo FISICAMENTE espacos de registros excluidos.
 * PROCESSO:
 *   1. Le todos os registros ATIVOS (que ainda tem chave na Arvore-B)
 *   2. Cria arquivo temporario banco_temp.dat
 *   3. Copia apenas registros ativos para o novo arquivo (sem buracos)
 *   4. Atualiza offsets na Arvore-B (posicoes mudaram!)
 *   5. Substitui banco.dat pelo arquivo compactado
 * QUANDO USAR: Apos remover varias imagens (Opcao 3) para liberar espaco.
 * EFEITO: Arquivo banco.dat fica menor, sem espacos desperdicados.
 */
int compactar_banco(BancoDados *banco)
{
    if (!banco || !banco->arquivo_dados)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return 0;
    }

    num_registros_temp = 0;
    capacidade_registros_temp = 0;
    registros_temp = NULL;

    long long raizAtual = BTree_ObterRRNRaiz();
    if (raizAtual == -1)
    {
        printf("Arvore vazia, nada para compactar.\n");
        return 1;
    }

    /* Usa arquivo de indice ja aberto em btree.c */
    FILE *arqIndice = NULL;
    coletar_para_listagem_recursivo(raizAtual, arqIndice);

    if (num_registros_temp == 0)
    {
        printf("Nenhum registro para compactar.\n");
        return 1;
    }

    printf("Compactando %d registro(s)...\n", num_registros_temp);

    FILE *novo_dados = fopen("banco_temp.dat", "wb");
    if (!novo_dados)
    {
        fprintf(stderr, "Erro ao criar arquivo temporario!\n");
        free(registros_temp);
        return 0;
    }

    for (int i = 0; i < num_registros_temp; i++)
    {
        fseek(banco->arquivo_dados, registros_temp[i].offset, SEEK_SET);

        int largura, altura, max_cinza, primeiro_pixel, num_sequencias;
        if (fread(&largura, sizeof(int), 1, banco->arquivo_dados) != 1 ||
            fread(&altura, sizeof(int), 1, banco->arquivo_dados) != 1 ||
            fread(&max_cinza, sizeof(int), 1, banco->arquivo_dados) != 1 ||
            fread(&primeiro_pixel, sizeof(int), 1, banco->arquivo_dados) != 1 ||
            fread(&num_sequencias, sizeof(int), 1, banco->arquivo_dados) != 1)
        {
            fprintf(stderr, "Erro ao ler registro %d durante compactacao!\n", i);
            fclose(novo_dados);
            free(registros_temp);
            return 0;
        }

        int *sequencias = malloc(num_sequencias * sizeof(int));
        if (!sequencias)
        {
            fprintf(stderr, "Erro ao alocar memoria para sequencias!\n");
            fclose(novo_dados);
            free(registros_temp);
            return 0;
        }

        if (fread(sequencias, sizeof(int), num_sequencias, banco->arquivo_dados) != (size_t)num_sequencias)
        {
            fprintf(stderr, "Erro ao ler sequencias do registro %d!\n", i);
            free(sequencias);
            fclose(novo_dados);
            free(registros_temp);
            return 0;
        }

        long long novo_offset = ftell(novo_dados);

        fwrite(&largura, sizeof(int), 1, novo_dados);
        fwrite(&altura, sizeof(int), 1, novo_dados);
        fwrite(&max_cinza, sizeof(int), 1, novo_dados);
        fwrite(&primeiro_pixel, sizeof(int), 1, novo_dados);
        fwrite(&num_sequencias, sizeof(int), 1, novo_dados);
        fwrite(sequencias, sizeof(int), num_sequencias, novo_dados);

        /* OTIMIZACAO: Atualiza offset sem remover/reinserir (O(log n) ao invés de 2xO(log n))
         * Compactacao nao altera chaves, apenas reposiciona dados fisicos */
        BTree_AtualizarOffset(registros_temp[i].chave, novo_offset);

        free(sequencias);
    }

    fclose(novo_dados);
    fclose(banco->arquivo_dados);

    remove(ARQUIVO_DADOS);
    rename("banco_temp.dat", ARQUIVO_DADOS);

    banco->arquivo_dados = fopen(ARQUIVO_DADOS, "rb+");

    free(registros_temp);
    registros_temp = NULL;

    printf("Banco compactado com sucesso!\n");
    return 1;
}

/*
 * Cria imagem media a partir de multiplas versoes com diferentes limiares.
 *
 * ALGORITMO DE RECONSTRUCAO (aproximacao da imagem original):
 *   1. Busca TODAS as versoes da imagem no banco (mesmo nome, limiares diferentes)
 *   2. Descomprime cada versao (pixels binarios: 0 ou 1)
 *   3. Calcula media pixel por pixel: media = (soma de todas versoes) / num_versoes
 *   4. Escala para tons de cinza: pixel_final = (media * 255)
 *   5. Salva como imagem PGM em tons de cinza (0-255)
 * QUALIDADE: Quanto mais versoes (limiares variados), melhor a aproximacao.
 * EXEMPLO: 6 versoes de "venus" com limiares 30,90,122,155,188,211 -> imagem cinza.
 * NOTA: liberar_imagem() ja faz free() da estrutura - nao fazer free() duplo!
 */
int criar_imagem_media_banco(BancoDados *banco, const char *nome_imagem, const char *nome_arquivo_saida)
{
    if (!banco || !banco->arquivo_dados)
    {
        fprintf(stderr, "Banco nao inicializado!\n");
        return 0;
    }

    FILE *arqIndice = fopen(ARQUIVO_INDICES, "rb");
    if (!arqIndice)
    {
        printf("Banco vazio.\n");
        return 0;
    }

    num_registros_temp = 0;
    capacidade_registros_temp = 0;
    registros_temp = NULL;

    long long raizAtual = BTree_ObterRRNRaiz();
    coletar_para_listagem_recursivo(raizAtual, arqIndice);
    fclose(arqIndice);

    ImagemPGM **imagens = NULL;
    int num_versoes = 0;

    for (int i = 0; i < num_registros_temp; i++)
    {
        if (strcmp(registros_temp[i].chave.nome, nome_imagem) == 0)
        {
            fseek(banco->arquivo_dados, registros_temp[i].offset, SEEK_SET);

            int largura, altura, max_cinza, primeiro_pixel, num_sequencias;
            if (fread(&largura, sizeof(int), 1, banco->arquivo_dados) != 1 ||
                fread(&altura, sizeof(int), 1, banco->arquivo_dados) != 1 ||
                fread(&max_cinza, sizeof(int), 1, banco->arquivo_dados) != 1 ||
                fread(&primeiro_pixel, sizeof(int), 1, banco->arquivo_dados) != 1 ||
                fread(&num_sequencias, sizeof(int), 1, banco->arquivo_dados) != 1)
            {
                fprintf(stderr, "Erro ao ler metadados da versao %d!\n", i);
                continue; /* Pula esta versao */
            }

            // VALIDACAO CRITICA: Verifica sanidade das dimensoes antes de descomprimir
            if (largura <= 0 || altura <= 0 || largura > 100000 || altura > 100000)
            {
                fprintf(stderr, "ERRO: Dimensoes invalidas detectadas (largura=%d, altura=%d)!\n", largura, altura);
                fprintf(stderr, "Dados corrompidos - pulando versao %d\n", i);
                continue;
            }

            if (num_sequencias <= 0 || num_sequencias > largura * altura * 2)
            {
                fprintf(stderr, "ERRO: Numero de sequencias invalido (%d)!\n", num_sequencias);
                fprintf(stderr, "Dados corrompidos - pulando versao %d\n", i);
                continue;
            }

            /* Le array de sequencias e converte para lista encadeada */
            int *array_temp = malloc(num_sequencias * sizeof(int));
            if (!array_temp)
            {
                fprintf(stderr, "Erro ao alocar memoria temporaria!\n");
                continue;
            }

            if (fread(array_temp, sizeof(int), num_sequencias, banco->arquivo_dados) != (size_t)num_sequencias)
            {
                fprintf(stderr, "Erro ao ler sequencias da versao %d!\n", i);
                free(array_temp);
                continue;
            }

            /* Converte array para lista encadeada */
            DadosComprimidos comp;
            comp.primeiro_pixel = primeiro_pixel;
            comp.num_sequencias = num_sequencias;
            comp.cabeca = NULL;
            comp.cauda = NULL;

            for (int k = 0; k < num_sequencias; k++)
            {
                NoSequencia *novo_no = malloc(sizeof(NoSequencia));
                if (!novo_no)
                {
                    fprintf(stderr, "Erro ao criar no da lista!\n");
                    /* Libera lista ja construida */
                    NoSequencia *atual = comp.cabeca;
                    while (atual)
                    {
                        NoSequencia *temp_no = atual;
                        atual = atual->prox;
                        free(temp_no);
                    }
                    free(array_temp);
                    goto proximo_registro; /* Pula para proxima versao */
                }

                novo_no->tamanho = array_temp[k];
                novo_no->prox = NULL;

                if (comp.cauda == NULL)
                {
                    comp.cabeca = novo_no;
                    comp.cauda = novo_no;
                }
                else
                {
                    comp.cauda->prox = novo_no;
                    comp.cauda = novo_no;
                }
            }

            free(array_temp); /* Libera array temporario */

            int **pixels = descomprimir_rle(&comp, largura, altura);

            /* Libera lista encadeada apos descompressao */
            NoSequencia *no_atual = comp.cabeca;
            while (no_atual)
            {
                NoSequencia *temp_no = no_atual;
                no_atual = no_atual->prox;
                free(temp_no);
            }

            if (pixels)
            {
                ImagemPGM *img = malloc(sizeof(ImagemPGM));
                if (!img)
                {
                    fprintf(stderr, "ERRO: Falha ao alocar ImagemPGM!\n");
                    // Libera pixels manualmente (nao pode usar liberar_imagem pois img e NULL)
                    for (int r = 0; r < altura; r++)
                    {
                        free(pixels[r]);
                    }
                    free(pixels);
                    continue;
                }

                strcpy(img->formato, "P2");
                img->largura = largura;
                img->altura = altura;
                img->max_cinza = max_cinza;
                img->pixels = pixels;

                // PROTECAO CRITICA: Valida realloc antes de usar
                ImagemPGM **temp = realloc(imagens, (num_versoes + 1) * sizeof(ImagemPGM *));
                if (!temp)
                {
                    fprintf(stderr, "ERRO CRITICO: Falha no realloc ao expandir array de imagens!\n");
                    liberar_imagem(img);
                    // Libera imagens ja coletadas e aborta
                    for (int j = 0; j < num_versoes; j++)
                    {
                        liberar_imagem(imagens[j]);
                    }
                    if (imagens)
                        free(imagens);
                    free(registros_temp);
                    return 0;
                }
                imagens = temp;

                imagens[num_versoes] = img;
                num_versoes++;

                printf("Versao %d encontrada: limiar=%d\n", num_versoes, registros_temp[i].chave.limiar);
            }
        }
    proximo_registro:; /* Label para goto em caso de erro na conversao para lista */
    }

    free(registros_temp);
    registros_temp = NULL;

    if (num_versoes < 2)
    {
        printf("Erro: necessario pelo menos 2 versoes (encontradas: %d).\n", num_versoes);
        for (int i = 0; i < num_versoes; i++)
        {
            liberar_imagem(imagens[i]);
        }
        if (imagens)
            free(imagens);
        return 0;
    }

    printf("Processando %d versao(es)...\n", num_versoes);

    ImagemPGM *media = criar_imagem_media(imagens, num_versoes);

    if (!media)
    {
        fprintf(stderr, "Erro ao criar imagem media!\n");
        for (int i = 0; i < num_versoes; i++)
        {
            liberar_imagem(imagens[i]);
        }
        free(imagens);
        return 0;
    }

    if (!salvar_imagem_pgm(media, nome_arquivo_saida))
    {
        fprintf(stderr, "Erro ao salvar imagem media!\n");
        liberar_imagem(media);
        for (int i = 0; i < num_versoes; i++)
        {
            liberar_imagem(imagens[i]);
        }
        free(imagens);
        return 0;
    }

    printf("Imagem media salva em: output/%s\n", nome_arquivo_saida);

    liberar_imagem(media);
    for (int i = 0; i < num_versoes; i++)
    {
        liberar_imagem(imagens[i]);
    }
    free(imagens);

    return 1;
}
