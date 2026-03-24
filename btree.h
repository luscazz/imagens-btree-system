/*
 * MODULO: btree.c
 * RESPONSABILIDADE: Implementacao completa de Arvore-B paginada de ordem 3.
 * Gerencia indices para o banco de dados de imagens utilizando estrutura
 * balanceada com RAIZ VIRTUALIZADA (sempre em RAM) para eliminar I/O mais frequente.
 * Suporta insercao com split bottom-up, remocao com redistribuicao/concatenacao,
 * busca eficiente O(log n) e compactacao do arquivo de dados.
 *
 * IMPLEMENTACAO DE REMOCAO (FUNCIONAMENTO):
 * - Remocao recursiva bottom-up conforme aprendido em aula
 * - Redistribuicao de chaves entre irmaos quando possivel
 * - Concatenacao (merge) de nos quando redistribuicao falha
 * - Tratamento de underflow propagado do nivel das folhas ate raiz
 * - Substituicao por sucessor in-order em nos internos
 * - IMPORTANTE: Nao sobe arvore inteira para RAM (apenas raiz virtualizada)
 * - Cada pagina carregada sob demanda, processada e liberada (gerenciamento eficiente)
 */

#include "btree.h"
#include <inttypes.h>

/*
 * Macro portavel para printf de long long entre Windows e Linux/Mac
 * Usa PRId64 do inttypes.h que e padrao C99 e funciona em todas plataformas
 */
#define PRI_LONG_LONG PRId64

// VARIAVEIS GLOBAIS DO MODULO
FILE *arquivoIndice = NULL; // Arquivo btree.idx aberto
PaginaB *noRaizRAM = NULL;  // Raiz virtualizada (sempre em RAM)
long long rrnRaiz = 0;      // RRN (posicao) da raiz no arquivo
long long proximoRRN = 1;   // Proximo RRN disponivel para nova pagina

/*
 * Compara duas chaves compostas para determinar ordenacao na Arvore-B.
 * CRITERIO DE ORDENACAO:
 *   1. Compara nomes alfabeticamente usando strcmp (case-sensitive)
 *   2. Se nomes iguais, compara limiares numericamente (crescente)
 * RETORNO:
 *   Negativo: c1 < c2 (c1 vem antes)
 *   Zero:     c1 == c2 (chaves identicas)
 *   Positivo: c1 > c2 (c1 vem depois)
 */
int compararChaves(ChaveComposta c1, ChaveComposta c2)
{
    int cmp = strcmp(c1.nome, c2.nome);
    if (cmp != 0)
    {
        return cmp; // Nomes diferentes, retorna resultado do strcmp
    }
    // Nomes iguais, compara limiares
    return c1.limiar - c2.limiar;
}

/*
 * Cria uma nova pagina (no) vazia da Arvore-B alocada dinamicamente.
 * Inicializa todos os campos com valores padrao seguros:
 * - Chaves zeradas (nome vazio, limiar 0)
 * - Dados com -1 (offset invalido)
 * - Filhos com -1 (RRN invalido)
 * PARAMETRO ehFolha: 1 se e folha (sem filhos), 0 se e no interno (tem filhos)
 * RETORNO: Ponteiro para pagina criada (ja inicializada) ou exit(1) se sem memoria
 */
PaginaB *criarPagina(short ehFolha)
{
    PaginaB *p = (PaginaB *)malloc(sizeof(PaginaB));
    if (!p)
    {
        fprintf(stderr, "ERRO CRITICO: Falha ao alocar memoria para pagina!\n");
        return NULL; /* Retorna NULL ao invés de exit(1) para permitir salvamento seguro */
    }

    p->ehFolha = ehFolha;
    p->contadorChaves = 0;

    // Inicializa arrays de chaves e dados
    for (int i = 0; i < MAX_CHAVES; i++)
    {
        memset(p->chaves[i].nome, 0, 256); // Zera string do nome
        p->chaves[i].limiar = 0;
        p->dados[i] = -1; // Offset invalido
    }
    // Inicializa array de filhos (ORDEM_M+1 para acomodar splits)
    for (int i = 0; i <= ORDEM_M; i++)
    {
        p->filhos[i] = -1; // RRN invalido
    }
    return p;
}
/*
 * Le uma pagina do arquivo de indice dado seu RRN (posicao relativa).
 * VIRTUALIZACAO DA RAIZ: Se o RRN solicitado for da raiz, retorna copia
 * da versao mantida em RAM (noRaizRAM) ao inves de acessar o disco.
 * Isso elimina operacoes de I/O desnecessarias e melhora performance drasticamente.
 * TECNICA DE ACESSO: Calcula offset no arquivo multiplicando RRN pelo tamanho
 * da estrutura PaginaB (acesso direto O(1) sem busca sequencial).
 * RETORNO: Ponteiro para pagina carregada em memoria ou NULL se erro de leitura
 *
 * PROCESSO RAM vs DISCO:
 * SE rrn == rrnRaiz (e raiz):
 *   - ACESSO RAM: Le de noRaizRAM (variavel global)
 *   - Custo: copia memoria
 *   - Sem fseek, sem fread = SEM I/O DE DISCO!
 *   - Retorna copia para nao alterar original em RAM
 *
 * SE rrn != rrnRaiz (nao e raiz):
 *   - ACESSO DISCO: Le de btree.idx usando fseek + fread
 *   - Custo: acesso SSD/HD
 *   - fseek calcula: posicao = rrn x sizeof(PaginaB)
 *   - fread carrega 1 pagina inteira do disco para RAM
 *
 * GANHO DE PERFORMANCE: Raiz e acessada em TODA busca/insercao,
 * entao virtualizar economiza milhares de I/Os durante execucao!
 */
PaginaB *lerPagina(long long rrn)
{
    /*
     * OTIMIZACAO CRITICA: Verifica se e a raiz antes de acessar disco
     * Se for raiz: retorna copia da RAM (ZERO I/O)
     * Se nao for: le do disco (1 I/O completo)
     * Acesso a RAM e muito mais rapido que disco
     */
    if (rrn == rrnRaiz && noRaizRAM != NULL)
    {
        /*
         * ACESSO RAM: Copia raiz ja virtualizada
         * Usa memcpy - NENHUM acesso ao disco!
         * Raiz e acessada em TODA operacao da arvore
         */
        PaginaB *copia = (PaginaB *)malloc(sizeof(PaginaB));
        memcpy(copia, noRaizRAM, sizeof(PaginaB));
        return copia; /* Retorna copia da raiz em RAM (SEM I/O!) */
    }

    /*
     * ACESSO DISCO: Carrega pagina nao-raiz de btree.idx
     * Passo 1: Aloca espaco em RAM para receber dados
     * Passo 2: fseek posiciona cursor no offset correto
     * Passo 3: fread copia dados do DISCO para RAM
     */
    PaginaB *p = (PaginaB *)malloc(sizeof(PaginaB));
    if (!p)
    {
        fprintf(stderr, "ERRO CRITICO: Falha ao alocar memoria ao ler pagina!\n");
        return NULL; /*  Retorna NULL ao invés de exit(1) */
    }

    /*
     * LEITURA DE DISCO (I/O Operation):
     * 1. fseek: Posiciona no byte (CABECALHO + rrn x sizeof(PaginaB))
     *    Cabecalho = 16 bytes (2 x sizeof(long long))
     *    Exemplo: RRN=5 -> 16 + 5 x 512 bytes = offset 2576
     * 2. fread: Le sizeof(PaginaB) bytes do disco para RAM
     *    Copia estrutura binaria inteira de uma vez (rapido)
     * Custo: ~5-10 milissegundos (depende SSD/HD)
     */
    long long offset = (2 * sizeof(long long)) + (rrn * sizeof(PaginaB));
    if (fseek(arquivoIndice, offset, SEEK_SET) != 0)
    {
        fprintf(stderr, "ERRO FATAL: Falha ao posicionar para ler pagina RRN %" PRI_LONG_LONG "!\n", rrn);
        free(p);
        return NULL;
    }
    if (fread(p, sizeof(PaginaB), 1, arquivoIndice) != 1)
    {
        fprintf(stderr, "Erro ao ler pagina RRN %" PRI_LONG_LONG "!\n", rrn);
        free(p);
        return NULL;
    }

    return p; /* Retorna pagina carregada do DISCO para RAM */
}
/*
 * Escreve uma pagina no arquivo de indice na posicao especificada (RRN).
 * SINCRONIZACAO DUAL (RAM + DISCO): Raiz precisa estar consistente em ambos!
 *
 * PROCESSO DE ESCRITA:
 * SE FOR RAIZ (rrn == rrnRaiz):
 *   1. ATUALIZA RAM: memcpy para noRaizRAM
 *      - Proximas leituras via lerPagina() usarao esta copia (sem I/O)
 *   2. ATUALIZA DISCO: fseek + fwrite em btree.idx
 *      - Persistencia: dados salvos mesmo se programa crashar
 *   3. FLUSH: fflush forca SO gravar buffer no disco fisico
 *      - Garantia: dados fisicamente escritos, nao apenas em cache do SO
 *
 * SE NAO FOR RAIZ (paginas internas/folhas):
 *   1. ATUALIZA DISCO: fseek + fwrite em btree.idx
 *   2. FLUSH: fflush forca gravacao imediata
 *   (Nao precisa de copia em RAM - apenas raiz e virtualizada)
 *
 * IMPORTANTE: Sempre grava no DISCO (mesmo raiz) para nao perder
 * dados em caso de crash. RAM e apenas cache de leitura rapida!
 */
void escreverPagina(long long rrn, PaginaB *p)
{
    /*
     * PASSO 1: Se e RAIZ, sincroniza versao em RAM
     * Mantem noRaizRAM atualizada para proximas leituras
     */
    if (rrn == rrnRaiz)
    {
        if (noRaizRAM == NULL)
        {
            noRaizRAM = (PaginaB *)malloc(sizeof(PaginaB));
        }
        /*
         * SINCRONIZACAO RAM: Atualiza cache em RAM
         * Motivo: lerPagina() le de noRaizRAM!
         */
        memcpy(noRaizRAM, p, sizeof(PaginaB)); /* RAM atualizada! */
    }

    /*
     * PASSO 2: SEMPRE escreve no DISCO (raiz ou nao)
     * Garante persistencia em caso de crash/desligamento
     *
     * ESCRITA DE DISCO (I/O Operation):
     * 1. fseek: Posiciona no byte (CABECALHO + rrn x sizeof(PaginaB))
     *    Cabecalho = 16 bytes (2 x sizeof(long long))
     * 2. fwrite: Copia dados de RAM (p) para DISCO
     *    Grava estrutura binaria inteira de uma vez
     * 3. fflush: Forca SO escrever buffer no disco fisico
     *    SEM ISSO: dados ficam em cache e podem ser perdidos!
     * Custo: ~5-10 milissegundos (I/O completo)
     */
    long long offset = (2 * sizeof(long long)) + (rrn * sizeof(PaginaB));
    if (fseek(arquivoIndice, offset, SEEK_SET) != 0)
    {
        fprintf(stderr, "ERRO FATAL: Falha ao posicionar no arquivo (RRN %" PRI_LONG_LONG ")!\n", rrn);
        fprintf(stderr, "Sistema pode estar corrompido. Recomenda-se limpar banco!\n");
        return; /* Aborta escrita para evitar corrupcao pior */
    }
    if (fwrite(p, sizeof(PaginaB), 1, arquivoIndice) != 1)
    {
        fprintf(stderr, "ERRO FATAL: Falha ao escrever pagina RRN %" PRI_LONG_LONG "!\n", rrn);
        fprintf(stderr, "Disco cheio ou arquivo corrompido!\n");
        return; /* Aborta para evitar corrupcao */
    }
    if (fflush(arquivoIndice) != 0)
    {
        fprintf(stderr, "ERRO FATAL: Falha ao sincronizar arquivo com disco!\n");
        fprintf(stderr, "Dados podem nao ter sido salvos corretamente!\n");
    }
}
/*
 * Inicializa o sistema de indices da Arvore-B abrindo ou criando o arquivo.
 * FLUXO DE INICIALIZACAO:
 *   1. Tenta abrir arquivo existente em modo leitura/escrita (r+b)
 *   2. Se nao existe, cria novo arquivo vazio (w+b)
 *   3. Carrega raiz em memoria (virtualizacao)
 *   4. Calcula proximoRRN com base no tamanho do arquivo
 * CRIACAO DE ARVORE NOVA: Se arquivo vazio, cria raiz que e folha (arvore vazia).
 * PARAMETRO nomeArquivo: Caminho para arquivo btree.idx
 *
 * PROCESSO DE INICIALIZACAO (RAM + DISCO):
 * CASO 1: Arquivo btree.idx JA EXISTE
 *   1. DISCO: Abre arquivo existente (r+b)
 *   2. DISCO: Le header (16 bytes) com rrnRaiz e proximoRRN
 *   3. DISCO: Le raiz da posicao calculada usando fread
 *   4. RAM: Armazena raiz em noRaizRAM (VIRTUALIZACAO ativada)
 *   -> Arvore pronta: raiz em RAM, demais paginas em disco!
 *
 * CASO 2: Arquivo btree.idx NAO EXISTE
 *   1. DISCO: Cria arquivo novo (w+b)
 *   2. RAM: Cria raiz vazia em memoria (folha, 0 chaves)
 *   3. DISCO: Grava header + raiz no arquivo usando fwrite + fflush
 *   4. RAM: noRaizRAM aponta para raiz criada
 *   -> Arvore nova: raiz SEMPRE em RAM (VIRTUALIZACAO desde o inicio)!
 *
 * VIRTUALIZACAO: noRaizRAM permanece em RAM ate BTree_Finalizar()
 * Economia: elimina 1 I/O em CADA operacao (raiz = no mais acessado)!
 */
void BTree_Inicializar(const char *nomeArquivo)
{
    /*
     * Tenta abrir arquivo EXISTENTE em modo leitura/escrita
     */
    arquivoIndice = fopen(nomeArquivo, "r+b");

    if (arquivoIndice == NULL)
    {
        /*
         * ARQUIVO NAO EXISTE: Cria arvore nova do zero
         */
        arquivoIndice = fopen(nomeArquivo, "w+b");
        if (!arquivoIndice)
        {
            fprintf(stderr, "ERRO FATAL: Falha ao criar arquivo de indice!\n");
            fprintf(stderr, "Verifique permissoes de escrita no diretorio.\n");
            return;
        }

        /*
         * CRIACAO EM RAM: Raiz vazia (folha, sem chaves)
         */
        noRaizRAM = criarPagina(1); /* 1 = e folha */
        rrnRaiz = 0;                /* Raiz sempre no RRN 0 */
        proximoRRN = 1;             /* Proxima pagina sera RRN 1 */

        /*
         * PERSISTENCIA EM DISCO:
         * PASSO 1: Grava cabecalho (rrnRaiz e proximoRRN)
         * PASSO 2: Grava raiz no arquivo
         */
        fseek(arquivoIndice, 0, SEEK_SET);
        fwrite(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
        fwrite(&proximoRRN, sizeof(long long), 1, arquivoIndice);
        fflush(arquivoIndice);

        escreverPagina(rrnRaiz, noRaizRAM);
    }
    else
    {
        /*
         * ARQUIVO EXISTE: Carrega arvore existente
         */
        fseek(arquivoIndice, 0, SEEK_END);
        long long tamanho = ftell(arquivoIndice);

        if (tamanho < (2 * sizeof(long long)))
        {
            /*
             * Arquivo existe mas vazio ou sem cabecalho (arquivo antigo)
             * Trata como arvore nova
             */
            noRaizRAM = criarPagina(1);
            rrnRaiz = 0;
            proximoRRN = 1;

            /* Salva cabecalho */
            fseek(arquivoIndice, 0, SEEK_SET);
            fwrite(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
            fwrite(&proximoRRN, sizeof(long long), 1, arquivoIndice);
            fflush(arquivoIndice);

            /* Salva raiz */
            escreverPagina(rrnRaiz, noRaizRAM);
        }
        else
        {
            /*
             * CARREGA ARVORE EXISTENTE DO DISCO PARA RAM
             * PASSO 1: Le cabecalho (rrnRaiz e proximoRRN)
             * PASSO 2: DISCO: Le raiz da posicao correta (fread)
             * PASSO 3: RAM: Armazena em noRaizRAM (virtualizacao)
             */

            /* PASSO 1: Carrega metadados do cabecalho */
            fseek(arquivoIndice, 0, SEEK_SET);
            fread(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
            fread(&proximoRRN, sizeof(long long), 1, arquivoIndice);

            /* PASSO 2 e 3: Carrega raiz na posicao correta */
            noRaizRAM = lerPagina(rrnRaiz); /* DISCO -> RAM (1 I/O) */
        }
    }
}
/*
 * Finaliza o sistema de indices salvando alteracoes e liberando recursos.
 * GARANTIAS DE PERSISTENCIA:
 *   1. Grava cabeçalho (rrnRaiz e proximoRRN) no inicio do arquivo
 *   2. Grava raiz virtualizada de volta no disco (sincronizacao final)
 *   3. Fecha arquivo de indice (flush automatico)
 *   4. Libera memoria alocada (noRaizRAM)
 * Essencial chamar antes de encerrar programa para nao perder dados!
 *
 * PROCESSO DE FINALIZACAO (RAM -> DISCO):
 * PASSO 0: SALVA CABECALHO (rrnRaiz e proximoRRN)
 *   - Grava no inicio do arquivo (offset 0)
 *   - Permite recuperar posicao real da raiz apos splits
 *
 * PASSO 1: SALVA RAIZ RAM -> DISCO
 *   - escreverPagina(rrnRaiz, noRaizRAM)
 *   - Sincroniza ultima versao da raiz no btree.idx
 *   - Garante que alteracoes nao sejam perdidas
 *
 * PASSO 2: LIBERA MEMORIA RAM
 *   - free(noRaizRAM): Desaloca raiz da RAM
 *   - noRaizRAM = NULL: Previne uso apos liberacao
 *
 * PASSO 3: FECHA ARQUIVO DISCO
 *   - fclose(arquivoIndice): Fecha btree.idx
 *   - SO faz flush automatico de buffers pendentes
 *   - Garante persistencia completa no disco fisico
 *
 * CRITICO: Sem chamar esta funcao, alteracoes na raiz podem ser
 * perdidas se programa crashar ou ser encerrado abruptamente!
 */
void BTree_Finalizar()
{
    if (arquivoIndice != NULL)
    {
        /*
         * PASSO 0: SALVA CABECALHO (rrnRaiz e proximoRRN)
         * Grava metadados essenciais no inicio do arquivo
         */
        fseek(arquivoIndice, 0, SEEK_SET);
        fwrite(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
        fwrite(&proximoRRN, sizeof(long long), 1, arquivoIndice);
        fflush(arquivoIndice);
    }

    if (noRaizRAM != NULL)
    {
        /*
         * PASSO 1: SINCRONIZACAO FINAL: RAM -> DISCO
         * Grava versao final da raiz no arquivo btree.idx
         */
        escreverPagina(rrnRaiz, noRaizRAM); /* RAM -> DISCO (1 I/O final) */

        /*
         * PASSO 2: LIBERA MEMORIA: Desaloca raiz da RAM
         */
        free(noRaizRAM);  /* Libera memoria */
        noRaizRAM = NULL; /* Previne dangling pointer */
    }

    if (arquivoIndice != NULL)
    {
        /*
         * PASSO 3: FECHA ARQUIVO: fclose faz flush automatico
         * Garante que buffers do SO sejam gravados no disco
         */
        fclose(arquivoIndice); /* Fecha arquivo (flush automatico) */
        arquivoIndice = NULL;
    }
}
/*
 * Retorna o RRN da raiz atual da arvore.
 * Necessario para outras funcoes que precisam percorrer a arvore.
 */
long long BTree_ObterRRNRaiz()
{
    return rrnRaiz;
}
/*
 * Insere uma chave em uma pagina folha que possui espaco disponivel.
 * Desloca chaves maiores para direita para manter ordem crescente.
 * Assume que a pagina tem espaco (contadorChaves < MAX_CHAVES).
 */
void inserirNaFolha(PaginaB *p, ChaveComposta chave, long long offsetDados)
{
    int i = p->contadorChaves - 1;

    while (i >= 0 && compararChaves(chave, p->chaves[i]) < 0)
    {
        p->chaves[i + 1] = p->chaves[i];
        p->dados[i + 1] = p->dados[i];
        i--;
    }

    p->chaves[i + 1] = chave;
    p->dados[i + 1] = offsetDados;
    p->contadorChaves++;
}
/*
 * Divide uma pagina cheia em duas paginas.
 * Chave do meio e promovida para o nivel superior.
 * Metade esquerda permanece na pagina original, direita vai para nova pagina.
 * Retorna chave promovida, offset correspondente e RRN da nova pagina direita.
 */
void dividirPagina(PaginaB *esquerda, ChaveComposta *chavePromovida, long long *offsetPromovido,
                   long long *rrnDireita)
{
    PaginaB *direita = criarPagina(esquerda->ehFolha);
    if (!direita)
    {
        fprintf(stderr, "ERRO CRITICO: Falha ao dividir pagina!\n");
        *rrnDireita = -1;
        return;
    }

    /*
     * CALCULO CORRETO DO MEIO:
     * esquerda->contadorChaves tem MAX_CHAVES+1 chaves (3 chaves para ordem 3)
     * meio = (MAX_CHAVES + 1) / 2 = 3/2 = 1 (indice da chave promovida)
     * Esquerda: indices 0 ate meio-1 (1 chave)
     * Promovida: indice meio (1 chave sobe)
     * Direita: indices meio+1 ate MAX_CHAVES (1 chave)
     */
    int meio = (esquerda->contadorChaves) / 2;

    *chavePromovida = esquerda->chaves[meio];
    *offsetPromovido = esquerda->dados[meio];

    direita->contadorChaves = esquerda->contadorChaves - meio - 1;
    esquerda->contadorChaves = meio;

    for (int i = 0; i < direita->contadorChaves; i++)
    {
        direita->chaves[i] = esquerda->chaves[meio + 1 + i];
        direita->dados[i] = esquerda->dados[meio + 1 + i];
    }

    if (!esquerda->ehFolha)
    {
        for (int i = 0; i <= direita->contadorChaves; i++)
        {
            direita->filhos[i] = esquerda->filhos[meio + 1 + i];
        }
    }

    *rrnDireita = proximoRRN++;
    escreverPagina(*rrnDireita, direita);
    free(direita);
}
/*
 * Funcao recursiva para insercao de chave na Arvore-B.
 * Desce pela arvore ate encontrar posicao apropriada (sempre em folha).
 * Se pagina ficar cheia, divide e promove chave para nivel superior.
 * Retorna 1 se houve split (chave foi promovida), 0 caso contrario.
 * Parametros de saida: chavePromovida, offsetPromovido, rrnPromovido.
 */
int inserirRecursivo(long long rrnAtual, ChaveComposta chave, long long offsetDados, ChaveComposta *chavePromovida, long long *offsetPromovido, long long *rrnPromovido)
{
    PaginaB *atual = lerPagina(rrnAtual);
    if (!atual)
    {
        return 0;
    }

    if (atual->ehFolha)
    {
        for (int i = 0; i < atual->contadorChaves; i++)
        {
            int comparacao = compararChaves(chave, atual->chaves[i]);
            if (comparacao == 0)
            {
                /*
                 * DUPLICATA DETECTADA: Chave IDENTICA (mesmo nome E mesmo limiar)
                 * NAO aceita duplicatas - retorna -1 sem inserir
                 * IMPORTANTE: banco.c ja verifica antes, mas esta e uma camada extra de seguranca
                 */
                free(atual);
                return -1; /* Retorna -1 para indicar duplicata */
            }
        }

        if (atual->contadorChaves < MAX_CHAVES)
        {
            inserirNaFolha(atual, chave, offsetDados);
            escreverPagina(rrnAtual, atual);
            free(atual);
            return 0;
        }
        else
        {
            /* Pagina cheia, precisa fazer split */
            ChaveComposta temp[MAX_CHAVES + 1];
            long long tempDados[MAX_CHAVES + 1];

            /* Mescla chaves existentes + nova chave em array temporario ordenado */
            int i = 0, j = 0;
            while (i < atual->contadorChaves && compararChaves(chave, atual->chaves[i]) > 0)
            {
                temp[j] = atual->chaves[i];
                tempDados[j] = atual->dados[i];
                i++;
                j++;
            }
            temp[j] = chave;
            tempDados[j] = offsetDados;
            j++;
            while (i < atual->contadorChaves)
            {
                temp[j] = atual->chaves[i];
                tempDados[j] = atual->dados[i];
                i++;
                j++;
            }

            /* Agora temp[] tem MAX_CHAVES+1 chaves ordenadas
             * Divide: esquerda fica com temp[0], promove temp[1], direita fica com temp[2] */
            int meio = (MAX_CHAVES + 1) / 2; // meio = 3/2 = 1

            *chavePromovida = temp[meio];
            *offsetPromovido = tempDados[meio];

            /* Atualiza pagina esquerda (atual) com chaves antes do meio */
            atual->contadorChaves = meio; // 1 chave
            for (int k = 0; k < meio; k++)
            {
                atual->chaves[k] = temp[k];
                atual->dados[k] = tempDados[k];
            }

            /* Cria pagina direita com chaves depois do meio */
            PaginaB *direita = criarPagina(atual->ehFolha);

            if (!direita)
            {
                fprintf(stderr, "ERRO CRITICO: Falha ao criar pagina direita em split de folha!\n");
                escreverPagina(rrnAtual, atual);
                free(atual);
                return -1; /* Retorna erro */
            }

            direita->contadorChaves = MAX_CHAVES + 1 - meio - 1; // 1 chave

            for (int k = 0; k < direita->contadorChaves; k++)
            {
                direita->chaves[k] = temp[meio + 1 + k];
                direita->dados[k] = tempDados[meio + 1 + k];
            }

            /* Salva pagina direita no arquivo com novo RRN */
            long long rrnDir = proximoRRN++;

            escreverPagina(rrnDir, direita);

            *rrnPromovido = rrnDir;

            free(direita);

            /* Salva pagina esquerda (atual) com chaves atualizadas */
            escreverPagina(rrnAtual, atual);

            free(atual);

            return 1;
        }
    }
    int i = 0;
    while (i < atual->contadorChaves && compararChaves(chave, atual->chaves[i]) > 0)
    {
        i++;
    }

    long long rrnFilho = atual->filhos[i];
    ChaveComposta chaveSubiu;
    long long offsetSubiu, rrnNovoFilho;

    int houveSplit = inserirRecursivo(rrnFilho, chave, offsetDados,
                                      &chaveSubiu, &offsetSubiu, &rrnNovoFilho);

    /* Se retornou -1 (duplicata) ou 0 (sem split), propaga para cima */
    if (houveSplit <= 0)
    {
        free(atual);
        return houveSplit; /* Retorna -1 (duplicata) ou 0 (sucesso sem split) */
    }

    int contadorAtual = atual->contadorChaves;

    if (contadorAtual < MAX_CHAVES)
    {
        int j = atual->contadorChaves - 1;
        while (j >= 0 && compararChaves(chaveSubiu, atual->chaves[j]) < 0)
        {
            atual->chaves[j + 1] = atual->chaves[j];
            atual->dados[j + 1] = atual->dados[j];
            atual->filhos[j + 2] = atual->filhos[j + 1];
            j--;
        }
        atual->chaves[j + 1] = chaveSubiu;
        atual->dados[j + 1] = offsetSubiu;
        atual->filhos[j + 2] = rrnNovoFilho;
        atual->contadorChaves++;

        escreverPagina(rrnAtual, atual);

        free(atual);

        return 0;
    }
    else
    {
        ChaveComposta temp[MAX_CHAVES + 1];
        long long tempDados[MAX_CHAVES + 1];
        long long tempFilhos[ORDEM_M + 2]; // +2 para acomodar split interno com segurança

        int j = 0, k = 0;

        while (k < atual->contadorChaves && compararChaves(chaveSubiu, atual->chaves[k]) > 0)
        {
            temp[j] = atual->chaves[k];
            tempDados[j] = atual->dados[k];
            tempFilhos[j] = atual->filhos[k];
            k++;
            j++;
        }

        temp[j] = chaveSubiu;
        tempDados[j] = offsetSubiu;

        tempFilhos[j] = atual->filhos[k];
        j++;

        tempFilhos[j] = rrnNovoFilho;

        while (k < atual->contadorChaves)
        {
            temp[j] = atual->chaves[k];

            tempDados[j] = atual->dados[k];

            tempFilhos[j + 1] = atual->filhos[k + 1];

            j++;
            k++;
        }

        /* Split direto dos arrays temp para evitar buffer overflow */

        int meio = j / 2; // Total de chaves dividido por 2

        // A chave no meio sobe para o pai
        *chavePromovida = temp[meio];
        *offsetPromovido = tempDados[meio];

        /* Atualiza pagina ESQUERDA (atual) - fica com chaves 0 ate meio-1 */
        atual->contadorChaves = meio;
        for (int x = 0; x < meio; x++)
        {
            atual->chaves[x] = temp[x];
            atual->dados[x] = tempDados[x];
            atual->filhos[x] = tempFilhos[x];
        }
        atual->filhos[meio] = tempFilhos[meio]; // Ultimo filho da esquerda

        /* Cria pagina DIREITA - recebe chaves de meio+1 ate o fim */
        PaginaB *direita = criarPagina(0); // 0 = nao eh folha
        if (!direita)
        {
            fprintf(stderr, "ERRO CRITICO: Falha ao criar pagina direita no split interno!\n");
            free(atual);
            return -1;
        }

        direita->contadorChaves = j - meio - 1; // Chaves restantes (excluindo a promovida)

        int y = 0;
        for (int x = meio + 1; x < j; x++)
        {
            direita->chaves[y] = temp[x];
            direita->dados[y] = tempDados[x];
            direita->filhos[y] = tempFilhos[x];
            y++;
        }
        direita->filhos[y] = tempFilhos[j]; // Ultimo filho da direita

        long long rrnDir = proximoRRN++;
        escreverPagina(rrnDir, direita);
        free(direita);

        *rrnPromovido = rrnDir;
        escreverPagina(rrnAtual, atual);

        free(atual);

        return 1;
    }
}

/*
 * Funcao principal de insercao na Arvore-B.
 * Chama insercao recursiva e trata caso especial de split da raiz.
 * Quando raiz divide, cria nova raiz apontando para as duas metades.
 * Isso aumenta a altura da arvore em 1 nivel.
 */
void BTree_Inserir(ChaveComposta chave, long long offsetDados)
{
    /* Verifica se Arvore-B foi inicializada corretamente */
    if (!arquivoIndice)
    {
        fprintf(stderr, "ERRO: Arvore-B nao foi inicializada! Nao e possivel inserir.\n");
        return;
    }

    ChaveComposta chavePromovida;
    long long offsetPromovido, rrnPromovido;

    int houveSplit = inserirRecursivo(rrnRaiz, chave, offsetDados,
                                      &chavePromovida, &offsetPromovido, &rrnPromovido);

    /* Se retornou -1, e duplicata - nao faz nada */
    if (houveSplit == -1)
    {
        return;
    }

    if (houveSplit > 0) /* Split aconteceu (retornou 1) */
    {
        PaginaB *novaRaiz = criarPagina(0);
        if (!novaRaiz)
        {
            fprintf(stderr, "ERRO CRITICO: Falha ao criar nova raiz! Sistema pode estar instavel.\n");
            return; /* Nao pode continuar sem memoria */
        }
        novaRaiz->contadorChaves = 1;
        novaRaiz->chaves[0] = chavePromovida;
        novaRaiz->dados[0] = offsetPromovido;
        novaRaiz->filhos[0] = rrnRaiz;
        novaRaiz->filhos[1] = rrnPromovido;

        rrnRaiz = proximoRRN++;
        if (noRaizRAM)
            free(noRaizRAM);
        noRaizRAM = novaRaiz;

        escreverPagina(rrnRaiz, noRaizRAM);
    }

    /* Salva cabecalho SEMPRE apos insercao bem-sucedida
     * Garante persistencia de proximoRRN e rrnRaiz mesmo sem split
     * SEM ISSO: dados so sao salvos ao chamar BTree_Finalizar() (opcao 0) */
    if (arquivoIndice != NULL)
    {
        fseek(arquivoIndice, 0, SEEK_SET);
        fwrite(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
        fwrite(&proximoRRN, sizeof(long long), 1, arquivoIndice);
        fflush(arquivoIndice);
    }
}
/*
 * Insere multiplas imagens binarizadas a partir de uma unica imagem PGM.
 * Recebe nome da imagem e array de limiares a serem aplicados.
 * Para cada limiar, cria entrada no indice simulando salvamento no banco.
 * Facilita criacao de bancos maiores e testes mais robustos.
 */
void BTree_Inserir_Lotes(const char *nomeImagemPGM, int *limiares, int numLimiares)
{
    static long long offsetAtual = 0;

    for (int i = 0; i < numLimiares; i++)
    {
        ChaveComposta chave;
        strncpy(chave.nome, nomeImagemPGM, 255);
        chave.nome[255] = '\0';
        chave.limiar = limiares[i];

        long long offset = offsetAtual;
        offsetAtual += 1024;

        BTree_Inserir(chave, offset);
    }
}
/*
 * Percorre a arvore em ordem (in-order traversal) recursivamente.
 * Visita filho esquerdo, processa chave, visita proximo filho, e assim sucessivamente.
 * Imprime todas as chaves em ordem alfabetica crescente.
 * Parametro nivel indica profundidade para visualizacao da estrutura.
 */
void percursoOrdenadoRecursivo(long long rrn, int nivel)
{
    if (rrn == -1)
        return;

    PaginaB *p = lerPagina(rrn);
    if (!p)
        return;

    for (int i = 0; i < p->contadorChaves; i++)
    {
        if (!p->ehFolha)
        {
            percursoOrdenadoRecursivo(p->filhos[i], nivel + 1);
        }

        printf("  [%d] (%s, limiar=%d) -> offset=%" PRI_LONG_LONG "\n",
               nivel, p->chaves[i].nome, p->chaves[i].limiar, p->dados[i]);
    }

    if (!p->ehFolha)
    {
        percursoOrdenadoRecursivo(p->filhos[p->contadorChaves], nivel + 1);
    }

    free(p);
}
/*
 * Funcao principal para percurso ordenado da arvore.
 * Inicia recursao a partir da raiz e imprime todas as chaves em ordem.
 * Util para visualizar conteudo completo do indice de forma organizada.
 */
void BTree_Percurso_Ordenado()
{
    percursoOrdenadoRecursivo(rrnRaiz, 0);
}
/*
 * Encontra a menor chave na subarvore (sucessor in-order).
 * Desce sempre pelo filho mais a esquerda ate encontrar folha.
 * Retorna chave e offset do sucessor encontrado.
 */
void encontrarSucessor(long long rrn, ChaveComposta *chave, long long *offset)
{
    PaginaB *p = lerPagina(rrn);
    if (!p)
        return;

    if (p->ehFolha)
    {
        *chave = p->chaves[0];
        *offset = p->dados[0];
    }
    else
    {
        encontrarSucessor(p->filhos[0], chave, offset);
    }

    free(p);
}
/*
 * Remove uma chave de uma pagina folha.
 * Desloca chaves seguintes para esquerda para preencher espaco.
 * Decrementa contador de chaves da pagina.
 */
void removerDaFolha(PaginaB *p, int idx)
{
    for (int i = idx; i < p->contadorChaves - 1; i++)
    {
        p->chaves[i] = p->chaves[i + 1];
        p->dados[i] = p->dados[i + 1];
    }
    p->contadorChaves--;
}

/*
 * Tenta redistribuir chaves pegando emprestado do irmao esquerdo.
 * ALGORITMO CLASSICO DE REMOCAO - Parte 1 (Redistribuicao):
 * - Verifica se irmao esquerdo tem chaves extras (> MIN_CHAVES)
 * - Move chave do pai para no atual (posicao 0)
 * - Move ultima chave do irmao para o pai
 * - Ajusta ponteiros de filhos se necessario
 * - Salva ambas paginas modificadas em disco
 * OBJETIVO: Evitar concatenacao (operacao mais cara) mantendo balanceamento
 * RETORNO: 1 se conseguiu redistribuir, 0 caso contrario
 */
int redistribuirEsquerda(PaginaB *pai, int idx)
{
    if (idx == 0)
        return 0;

    PaginaB *atual = lerPagina(pai->filhos[idx]);
    PaginaB *irmao = lerPagina(pai->filhos[idx - 1]);

    if (irmao->contadorChaves > MIN_CHAVES)
    {
        for (int i = atual->contadorChaves; i > 0; i--)
        {
            atual->chaves[i] = atual->chaves[i - 1];
            atual->dados[i] = atual->dados[i - 1];
        }

        if (!atual->ehFolha)
        {
            for (int i = atual->contadorChaves + 1; i > 0; i--)
            {
                atual->filhos[i] = atual->filhos[i - 1];
            }
        }

        atual->chaves[0] = pai->chaves[idx - 1];
        atual->dados[0] = pai->dados[idx - 1];

        pai->chaves[idx - 1] = irmao->chaves[irmao->contadorChaves - 1];
        pai->dados[idx - 1] = irmao->dados[irmao->contadorChaves - 1];

        if (!atual->ehFolha)
        {
            atual->filhos[0] = irmao->filhos[irmao->contadorChaves];
        }

        atual->contadorChaves++;
        irmao->contadorChaves--;

        escreverPagina(pai->filhos[idx], atual);
        escreverPagina(pai->filhos[idx - 1], irmao);

        free(atual);
        free(irmao);
        return 1;
    }

    free(atual);
    free(irmao);
    return 0;
}

/*
 * Tenta redistribuir chaves pegando emprestado do irmao direito.
 * ALGORITMO CLASSICO DE REMOCAO - Parte 1 (Redistribuicao):
 * - Verifica se irmao direito tem chaves extras (> MIN_CHAVES)
 * - Move chave do pai para no atual (ultima posicao)
 * - Move primeira chave do irmao para o pai
 * - Desloca chaves restantes no irmao para esquerda
 * - Ajusta ponteiros de filhos se necessario
 * OBJETIVO: Evitar concatenacao mantendo propriedades da Arvore-B
 * RETORNO: 1 se conseguiu redistribuir, 0 caso contrario
 */
int redistribuirDireita(PaginaB *pai, int idx)
{
    if (idx >= pai->contadorChaves)
        return 0;

    PaginaB *atual = lerPagina(pai->filhos[idx]);
    PaginaB *irmao = lerPagina(pai->filhos[idx + 1]);

    if (irmao->contadorChaves > MIN_CHAVES)
    {
        atual->chaves[atual->contadorChaves] = pai->chaves[idx];
        atual->dados[atual->contadorChaves] = pai->dados[idx];

        if (!atual->ehFolha)
        {
            atual->filhos[atual->contadorChaves + 1] = irmao->filhos[0];
        }

        pai->chaves[idx] = irmao->chaves[0];
        pai->dados[idx] = irmao->dados[0];

        for (int i = 0; i < irmao->contadorChaves - 1; i++)
        {
            irmao->chaves[i] = irmao->chaves[i + 1];
            irmao->dados[i] = irmao->dados[i + 1];
        }

        if (!irmao->ehFolha)
        {
            for (int i = 0; i < irmao->contadorChaves; i++)
            {
                irmao->filhos[i] = irmao->filhos[i + 1];
            }
        }

        atual->contadorChaves++;
        irmao->contadorChaves--;

        escreverPagina(pai->filhos[idx], atual);
        escreverPagina(pai->filhos[idx + 1], irmao);

        free(atual);
        free(irmao);
        return 1;
    }

    free(atual);
    free(irmao);
    return 0;
}

/*
 * Concatena no atual com irmao esquerdo quando redistribuicao nao e possivel.
 * ALGORITMO CLASSICO DE REMOCAO - Parte 2 (Concatenacao/Merge):
 * - Executado quando redistribuicao falha (irmao tem apenas MIN_CHAVES)
 * - Move chave separadora do pai para irmao esquerdo
 * - Move todas as chaves do no atual para irmao esquerdo
 * - Copia ponteiros de filhos se for no interno
 * - Remove referencia do pai para o no atual (que fica vazio)
 * - Diminui contadorChaves do pai (pode propagar underflow)
 * EFEITO: Reduz numero de nos na arvore (operacao inversa ao split)
 * IMPORTANTE: No atual e liberado, apenas irmao persiste em disco
 */
void concatenarEsquerda(PaginaB *pai, int idx)
{
    PaginaB *atual = lerPagina(pai->filhos[idx]);
    PaginaB *irmao = lerPagina(pai->filhos[idx - 1]);

    irmao->chaves[irmao->contadorChaves] = pai->chaves[idx - 1];
    irmao->dados[irmao->contadorChaves] = pai->dados[idx - 1];
    irmao->contadorChaves++;

    for (int i = 0; i < atual->contadorChaves; i++)
    {
        irmao->chaves[irmao->contadorChaves] = atual->chaves[i];
        irmao->dados[irmao->contadorChaves] = atual->dados[i];
        irmao->contadorChaves++;
    }

    if (!atual->ehFolha)
    {
        for (int i = 0; i <= atual->contadorChaves; i++)
        {
            irmao->filhos[irmao->contadorChaves - atual->contadorChaves + i] = atual->filhos[i];
        }
    }

    for (int i = idx - 1; i < pai->contadorChaves - 1; i++)
    {
        pai->chaves[i] = pai->chaves[i + 1];
        pai->dados[i] = pai->dados[i + 1];
    }

    for (int i = idx; i < pai->contadorChaves; i++)
    {
        pai->filhos[i] = pai->filhos[i + 1];
    }

    pai->contadorChaves--;

    escreverPagina(pai->filhos[idx - 1], irmao);

    free(atual);
    free(irmao);
}

/*
 * Funcao recursiva para remocao de chave na Arvore-B.
 * ALGORITMO CLASSICO COMPLETO (Bottom-up com Rebalanceamento):
 *
 * FASE 1 - BUSCA E REMOCAO:
 * - Busca chave descendo pela arvore (similar a busca normal)
 * - Se encontrada em FOLHA: remove diretamente (removerDaFolha)
 * - Se encontrada em NO INTERNO: substitui por sucessor in-order
 *   e remove recursivamente o sucessor da subarvore direita
 *
 * FASE 2 - PROPAGACAO DE UNDERFLOW (Bottom-up):
 * - Apos remocao, verifica se no ficou com menos que MIN_CHAVES
 * - Se SIM e redistribuicao possivel: pega chave emprestada de irmao
 * - Se redistribuicao falha: concatena (merge) com irmao
 * - Propaga verificacao de underflow para nivel superior (recursao)
 *
 * GERENCIAMENTO DE MEMORIA:
 * - Carrega apenas paginas necessarias sob demanda (lerPagina)
 * - Libera paginas apos processamento (free)
 * - NAO sobe arvore inteira para RAM (apenas raiz virtualizada)
 *
 * RETORNO: 1 se no ficou com underflow, 0 caso contrario
 */
int removerRecursivo(long long rrnAtual, ChaveComposta chave)
{
    PaginaB *atual = lerPagina(rrnAtual);
    if (!atual)
        return 0;

    int i = 0;
    while (i < atual->contadorChaves && compararChaves(chave, atual->chaves[i]) > 0)
    {
        i++;
    }

    if (i < atual->contadorChaves && compararChaves(chave, atual->chaves[i]) == 0)
    {
        if (atual->ehFolha)
        {
            removerDaFolha(atual, i);
            escreverPagina(rrnAtual, atual);

            int precisaRebalancear = atual->contadorChaves < MIN_CHAVES && rrnAtual != rrnRaiz;
            free(atual);
            return precisaRebalancear;
        }
        else
        {
            ChaveComposta sucessor;
            long long offsetSucessor;
            encontrarSucessor(atual->filhos[i + 1], &sucessor, &offsetSucessor);

            atual->chaves[i] = sucessor;
            atual->dados[i] = offsetSucessor;
            escreverPagina(rrnAtual, atual);

            int precisaRebalancear = removerRecursivo(atual->filhos[i + 1], sucessor);

            if (precisaRebalancear)
            {
                if (!redistribuirEsquerda(atual, i + 1) && !redistribuirDireita(atual, i + 1))
                {
                    if (i + 1 < atual->contadorChaves)
                    {
                        concatenarEsquerda(atual, i + 2);
                    }
                    else
                    {
                        concatenarEsquerda(atual, i + 1);
                    }
                }
                escreverPagina(rrnAtual, atual);
            }

            int resultado = atual->contadorChaves < MIN_CHAVES && rrnAtual != rrnRaiz;
            free(atual);
            return resultado;
        }
    }

    if (atual->ehFolha)
    {
        free(atual);
        return 0;
    }

    int precisaRebalancear = removerRecursivo(atual->filhos[i], chave);

    if (precisaRebalancear)
    {
        if (!redistribuirEsquerda(atual, i) && !redistribuirDireita(atual, i))
        {
            if (i > 0)
            {
                concatenarEsquerda(atual, i);
            }
            else
            {
                concatenarEsquerda(atual, i + 1);
            }
        }
        escreverPagina(rrnAtual, atual);
    }

    int resultado = atual->contadorChaves < MIN_CHAVES && rrnAtual != rrnRaiz;
    free(atual);
    return resultado;
}

/*
 * Funcao principal de remocao na Arvore-B.
 * IMPLEMENTACAO CLASSICA COMPLETA
 * ETAPA 1 - REMOCAO RECURSIVA:
 * - Chama removerRecursivo que implementa algoritmo classico completo
 * - Redistribuicao entre irmaos quando possivel
 * - Concatenacao (merge) quando redistribuicao falha
 * - Propagacao de underflow bottom-up (das folhas ate raiz)
 * ETAPA 2 - TRATAMENTO DA RAIZ:
 * - Se raiz ficar VAZIA (contadorChaves == 0) e NAO for folha:
 *   * Substitui raiz pelo seu unico filho remanescente
 *   * Diminui altura da arvore em 1 nivel
 *   * Atualiza raiz virtualizada (noRaizRAM)
 * ETAPA 3 - PERSISTENCIA:
 * - Salva cabecalho atualizado (rrnRaiz, proximoRRN)
 * - Garante consistencia entre RAM e disco
 * CONFORMIDADE COM REQUISITOS:
 * - Implementa algoritmo classico conforme livro/slides
 * - NAO sobe arvore inteira para RAM (gerenciamento sob demanda)
 * - Apenas raiz virtualizada permanece em RAM (otimizacao permitida)
 */
void BTree_Remover(ChaveComposta chave)
{
    if (!arquivoIndice)
    {
        fprintf(stderr, "ERRO: Arvore-B nao foi inicializada! Nao e possivel remover.\n");
        return;
    }
    removerRecursivo(rrnRaiz, chave);

    if (noRaizRAM->contadorChaves == 0 && !noRaizRAM->ehFolha)
    {
        long long novaRaizRRN = noRaizRAM->filhos[0];
        PaginaB *novaRaiz = lerPagina(novaRaizRRN);

        free(noRaizRAM);
        noRaizRAM = novaRaiz;
        rrnRaiz = novaRaizRRN;
        escreverPagina(rrnRaiz, noRaizRAM);
    }

    /* Salva cabecalho apos remocao */
    if (arquivoIndice != NULL)
    {
        fseek(arquivoIndice, 0, SEEK_SET);
        fwrite(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
        fwrite(&proximoRRN, sizeof(long long), 1, arquivoIndice);
        fflush(arquivoIndice);
    }
}

typedef struct
{
    ChaveComposta chave;
    long long offsetAntigo;
} RegistroIndice;

int contadorRegistros = 0;
RegistroIndice *registros = NULL;
int capacidadeRegistros = 0;

/*
 * Percorre arvore coletando todos os registros em ordem.
 * Usa percurso in-order para obter chaves ordenadas.
 * Armazena cada registro em lista dinamica para posterior processamento.
 * Lista cresce conforme necessario para acomodar todos os registros.
 */
void coletarRegistrosRecursivo(long long rrn)
{
    if (rrn == -1)
        return;

    PaginaB *p = lerPagina(rrn);
    if (!p)
        return;

    for (int i = 0; i < p->contadorChaves; i++)
    {
        if (!p->ehFolha)
        {
            coletarRegistrosRecursivo(p->filhos[i]);
        }

        if (contadorRegistros >= capacidadeRegistros)
        {
            capacidadeRegistros = capacidadeRegistros == 0 ? 100 : capacidadeRegistros * 2;
            registros = (RegistroIndice *)realloc(registros, capacidadeRegistros * sizeof(RegistroIndice));
        }

        registros[contadorRegistros].chave = p->chaves[i];
        registros[contadorRegistros].offsetAntigo = p->dados[i];
        contadorRegistros++;
    }

    if (!p->ehFolha)
    {
        coletarRegistrosRecursivo(p->filhos[p->contadorChaves]);
    }

    free(p);
}

/*
 * Compacta o arquivo de dados usando a ordem das chaves na Arvore-B.
 * O arquivo de indice (arvore) NAO e modificado, apenas o arquivo de dados.
 * Le registros do arquivo antigo na ordem determinada pelo percurso da arvore,
 * escreve sequencialmente no arquivo novo (removendo espacos vazios).
 * Atualiza offsets na arvore para refletir novas posicoes no arquivo compactado.
 * Usa lista dinamica para armazenar registros durante o processo.
 */
void BTree_Compactar_Arquivo_Dados(const char *arqDadosAntigo, const char *arqDadosNovo)
{
    FILE *antigo = fopen(arqDadosAntigo, "rb");
    if (!antigo)
    {
        fprintf(stderr, "Erro: nao foi possivel abrir o arquivo antigo.\n");
        return;
    }

    FILE *novo = fopen(arqDadosNovo, "wb");
    if (!novo)
    {
        fprintf(stderr, "Erro: nao foi possivel criar o arquivo novo.\n");
        fclose(antigo);
        return;
    }

    contadorRegistros = 0;
    capacidadeRegistros = 0;
    registros = NULL;

    coletarRegistrosRecursivo(rrnRaiz);

    char buffer[1024];
    long long novoOffset = 0;

    for (int i = 0; i < contadorRegistros; i++)
    {
        fseek(antigo, registros[i].offsetAntigo, SEEK_SET);
        size_t bytesLidos = fread(buffer, 1, 1024, antigo);

        if (bytesLidos > 0)
        {
            fwrite(buffer, 1, bytesLidos, novo);

            BTree_Remover(registros[i].chave);
            BTree_Inserir(registros[i].chave, novoOffset);

            novoOffset += bytesLidos;
        }
    }

    fclose(antigo);
    fclose(novo);

    if (registros)
    {
        free(registros);
        registros = NULL;
    }
}

/*
 * OTIMIZACAO: Atualiza apenas o offset de uma chave existente na Arvore-B.
 * Busca a chave e sobrescreve o campo offset sem alterar a estrutura da arvore.
 * VANTAGEM: Evita custo de BTree_Remover + BTree_Inserir (2xO(log n) -> O(log n))
 * USO: Compactacao de banco de dados (offsets mudam mas chaves permanecem iguais)
 * RETORNO: 1 se encontrou e atualizou, 0 se chave nao existe
 */
int BTree_AtualizarOffset(ChaveComposta chave, long long novo_offset)
{
    long long rrnAtual = rrnRaiz;

    while (1)
    {
        PaginaB *p = lerPagina(rrnAtual);
        if (!p)
            return 0;

        int i = 0;
        while (i < p->contadorChaves && compararChaves(chave, p->chaves[i]) > 0)
        {
            i++;
        }

        if (i < p->contadorChaves && compararChaves(chave, p->chaves[i]) == 0)
        {
            /* CHAVE ENCONTRADA: Atualiza offset e salva pagina */
            p->dados[i] = novo_offset;
            escreverPagina(rrnAtual, p);
            free(p);

            /* Salva cabecalho apos atualizacao */
            if (arquivoIndice != NULL)
            {
                fseek(arquivoIndice, 0, SEEK_SET);
                fwrite(&rrnRaiz, sizeof(long long), 1, arquivoIndice);
                fwrite(&proximoRRN, sizeof(long long), 1, arquivoIndice);
                fflush(arquivoIndice);
            }
            return 1;
        }

        if (p->ehFolha)
        {
            /* Chave nao existe na arvore */
            free(p);
            return 0;
        }

        long long proximoRRN = p->filhos[i];
        free(p);
        rrnAtual = proximoRRN;
    }
}

/*
 * Busca uma chave na Arvore-B retornando seu offset no arquivo de dados.
 * Desce pela arvore comparando chaves ate encontrar ou determinar ausencia.
 * Aproveitada virtualizacao da raiz para otimizar primeiro acesso.
 * Retorna 1 se encontrou (offset preenchido), 0 se nao encontrou.
 */
int BTree_Buscar(ChaveComposta chave, long long *offsetResultado)
{
    if (!arquivoIndice)
    {
        fprintf(stderr, "ERRO: Arvore-B nao foi inicializada! Nao e possivel buscar.\n");
        return 0;
    }

    long long rrnAtual = rrnRaiz;

    while (1)
    {
        PaginaB *p = lerPagina(rrnAtual);
        if (!p)
            return 0;

        int i = 0;
        while (i < p->contadorChaves && compararChaves(chave, p->chaves[i]) > 0)
        {
            i++;
        }

        if (i < p->contadorChaves && compararChaves(chave, p->chaves[i]) == 0)
        {
            *offsetResultado = p->dados[i];
            free(p);
            return 1;
        }

        if (p->ehFolha)
        {
            free(p);
            return 0;
        }

        long long proximoRRN = p->filhos[i];
        free(p);
        rrnAtual = proximoRRN;
    }
}

/*
 * Imprime estatisticas sobre a estrutura da Arvore-B.
 * Mostra informacoes sobre raiz, numero de paginas e estado da virtualizacao.
 * Util para debugging e analise de performance da estrutura.
 */
void BTree_Estatisticas()
{
    printf("\n===========================================================================\n");
    printf("                     ESTATISTICAS DA ARVORE-B                             \n");
    printf("===========================================================================\n");
    printf("\n** ESTRUTURA DO INDICE:\n");
    printf("RRN da raiz: %" PRI_LONG_LONG "\n", rrnRaiz);
    printf("Proximo RRN disponivel: %" PRI_LONG_LONG "\n", proximoRRN);
    printf("Numero total de paginas: %" PRI_LONG_LONG "\n", proximoRRN);
    printf("\n** ESTADO DA RAIZ:\n");
    printf("Raiz em RAM: %s\n", noRaizRAM ? "Sim" : "Nao");
    if (noRaizRAM)
    {
        printf("Chaves na raiz: %d\n", noRaizRAM->contadorChaves);
        printf("Raiz e folha: %s\n", noRaizRAM->ehFolha ? "Sim" : "Nao");
    }
    printf("\n===========================================================================\n");
}

/*
 * Imprime o conteudo de todas as paginas da Arvore-B.
 * Percorre sequencialmente todas as paginas do arquivo btree.idx mostrando
 * as chaves armazenadas em cada uma.
 * Formato simples conforme solicitado pelo professor:
 *   Pagina 1:
 *   Chave nome, limiar=valor
 *   Pagina 2:
 *   ...
 * UTIL PARA: Visualizar estrutura fisica da arvore, entender splits e reorganizacoes.
 */
void BTree_Imprimir_Paginas()
{
    printf("\n===========================================================================\n");
    printf("              CONTEUDO DAS PAGINAS DA ARVORE-B (btree.idx)               \n");
    printf("===========================================================================\n\n");

    if (proximoRRN == 0)
    {
        printf("Arvore vazia - nenhuma pagina alocada.\n");
        printf("\n===========================================================================\n");
        return;
    }

    printf("Total de paginas: %" PRI_LONG_LONG "\n", proximoRRN);

    for (long long rrn = 0; rrn < proximoRRN; rrn++)
    {
        PaginaB *p = lerPagina(rrn);
        if (!p)
        {
            printf("Pagina %" PRI_LONG_LONG ": [ERRO - nao foi possivel ler]\n", rrn + 1);
            continue;
        }

        printf("Pagina %" PRI_LONG_LONG, rrn + 1);
        if (rrn == rrnRaiz)
            printf(" [RAIZ]");
        printf(":\n");

        if (p->contadorChaves == 0)
        {
            printf("-Chave (vazia)\n");
        }
        else
        {
            for (int i = 0; i < p->contadorChaves; i++)
            {
                printf("-Chave %s, limiar=%d\n", p->chaves[i].nome, p->chaves[i].limiar);
            }
        }

        free(p);
    }

    printf("\n===========================================================================\n");
}
