/*
 * MODULO: interface_menu.c
 * RESPONSABILIDADE: Interface de usuario e controle do menu principal.
 * Exibe opcoes, processa entrada do usuario e coordena chamadas entre modulos
 * (banco.c, btree.c, proc_imagens.c). Gerencia ciclo de vida do sistema e
 * validacao de entradas do usuario.
 */
#include "interface_menu.h"

static BancoDados *banco_global = NULL;

/*
 * Apresenta o menu principal do sistema com todas as opcoes disponiveis.
 * Interface organizada mostrando funcionalidades completas do banco de imagens.
 */
void exibir_menu_principal()
{
    printf("\n===========================================================================\n");
    printf("                      SISTEMA DE GERENCIAMENTO DE IMAGENS                    \n");
    printf("===========================================================================\n");
    printf("\nOPCOES DISPONIVEIS:\n\n");
    printf("1. INSERIR IMAGEM\n");
    printf("   - Carrega imagem PGM da pasta data, aplica limiarizacao binaria\n");
    printf("   - Armazena no banco usando compressao RLE e Arvore-B\n");
    printf("\n2. INSERIR MULTIPLOS LIMIARES\n");
    printf("   - Insere uma imagem PGM com varios limiares de uma vez\n");
    printf("   - Facilita criacao de bancos maiores para testes\n");
    printf("\n3. REMOVER IMAGEM\n");
    printf("   - Remove a chave do indice (Arvore-B)\n");
    printf("   - Imagem fica inacessivel, mas dados ainda ocupam espaco\n");
    printf("   - Use Opcao 6 para liberar espaco em disco\n");
    printf("\n4. RECUPERAR IMAGEM\n");
    printf("   - Extrai uma imagem do banco e salva como arquivo PGM\n");
    printf("   - Especifique o nome da imagem e o limiar usado\n");
    printf("\n5. LISTAR IMAGENS\n");
    printf("   - Mostra todas as imagens armazenadas no banco\n");
    printf("   - Usa percurso ordenado da Arvore-B\n");
    printf("\n6. COMPACTAR BANCO\n");
    printf("   - Remove FISICAMENTE os dados de imagens excluidas\n");
    printf("   - Reorganiza arquivo liberando espaco em disco\n");
    printf("   - Necessario apos usar Opcao 3 (Remover)\n");
    printf("\n7. IMAGEM MEDIA\n");
    printf("   - Reconstroi aproximacao da imagem original\n");
    printf("   - Requer pelo menos 2 versoes com limiares diferentes\n");
    printf("   - Quanto mais versoes, melhor a qualidade final\n");
    printf("\n8. ESTATISTICAS DA ARVORE\n");
    printf("   - Exibe informacoes sobre a estrutura da Arvore-B\n");
    printf("   - Numero de paginas, altura, estado da raiz\n");
    printf("\n9. IMPRIMIR PAGINAS DA ARVORE\n");
    printf("   - Mostra o conteudo de cada pagina da Arvore-B\n");
    printf("   - Util para visualizar estrutura fisica e entender splits\n");
    printf("\n0. SAIR\n");
    printf("   - Encerra o programa salvando todas as alteracoes\n");
    printf("   - IMPORTANTE: Use sempre esta opcao para salvar os dados!\n");
    printf("\n===========================================================================\n");
    printf("OPCAO: ");
}

/*
 * Coordena o fluxo principal de execucao do sistema completo.
 * Inicializa Arvore-B e banco de dados, apresenta menu interativo e processa opcoes.
 * Garante encerramento seguro salvando todas as alteracoes.
 * FLUXO DE INICIALIZACAO:
 *   1. Inicializa Arvore-B (BTree_Inicializar) - carrega/cria btree.idx
 *   2. Inicializa banco de dados (inicializar_banco) - abre/cria banco.dat
 *   3. Loop do menu ate usuario escolher sair (opcao 0)
 *   4. Finaliza banco (fechar_banco) e Arvore-B (BTree_Finalizar)
 * RETORNO: 0 se sucesso, 1 se erro critico na inicializacao
 */
int executar_sistema()
{
    printf("Iniciando Banco de Imagens com Arvore-B...\n");
    BTree_Inicializar("btree.idx");
    banco_global = inicializar_banco();
    if (!banco_global)
    {
        fprintf(stderr, "ERRO CRITICO: Falha ao inicializar banco!\n");
        fprintf(stderr, "Verifique permissoes de escrita no diretorio.\n");
        BTree_Finalizar();
        return 1;
    }
    printf("Sistema inicializado com sucesso!\n\n");
    int opcao;
    int continuar = 1;
    while (continuar)
    {
        exibir_menu_principal();
        opcao = ler_inteiro_validado("");

        // Se EOF detectado (-1), continua no loop mostrando menu novamente
        if (opcao == -1)
        {
            printf("Tente novamente ou pressione Ctrl+C para forcar saida.\n");
            continue;
        }
        switch (opcao)
        {
        case 1:
            if (banco_global)
            {
                processar_inserir_imagem();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 2:
            if (banco_global)
            {
                processar_inserir_multiplos_limiares();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 3:
            if (banco_global)
            {
                processar_remover_imagem();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 4:
            if (banco_global)
            {
                processar_recuperar_imagem();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 5:
            if (banco_global)
            {
                processar_listar_imagens();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 6:
            if (banco_global)
            {
                processar_compactar_banco();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 7:
            if (banco_global)
            {
                processar_imagem_media();
            }
            else
            {
                printf("\nERRO: Banco nao esta disponivel!\n");
                pausar_programa();
            }
            break;
        case 8:
            processar_estatisticas();
            break;
        case 9:
            processar_imprimir_paginas();
            break;
        case 0:
            printf("\nEncerrando sistema...\n");
            continuar = 0;
            break;
        default:
            printf("\nOpcao invalida! Tente novamente.\n");
            pausar_programa();
        }
    }
    fechar_banco(banco_global);
    BTree_Finalizar();
    printf("Sistema encerrado com sucesso!\n");
    return 0;
}

/*
 * Processa insercao de nova imagem no banco.
 * Solicita arquivo PGM, nome identificador e limiar para binarizacao.
 * Carrega, limiariza, comprime RLE e indexa na Arvore-B.
 * PIPELINE DE PROCESSAMENTO:
 *   1. Usuario fornece: nome_arquivo.pgm, nome_imagem, limiar
 *   2. Carrega PGM da pasta data/ (carregar_imagem_pgm)
 *   3. Aplica limiarizacao binaria (aplicar_limiarizacao)
 *   4. Comprime com RLE (comprimir_rle)
 *   5. Salva em banco.dat e adiciona chave na Arvore-B
 * INDEXACAO: A chave composta (nome_imagem, limiar) e inserida na Arvore-B
 * com o offset do registro no banco.dat para acesso direto O(log n).
 */
void processar_inserir_imagem()
{
    printf("\nOPCAO 1 DIGITADA: INSERIR NOVA IMAGEM\n");
    printf("Carrega imagem PGM, aplica limiarizacao e armazena no banco (RLE + Arvore-B).\n");
    char nome_arquivo[256];
    char nome_imagem[256];
    int limiar;
    printf("\nArquivo PGM na pasta data/ (ex: foto.pgm): ");
    if (fgets(nome_arquivo, sizeof(nome_arquivo), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_arquivo[strcspn(nome_arquivo, "\n")] = '\0';

    if (strlen(nome_arquivo) == 0)
    {
        printf("Nome de arquivo invalido!\n");
        pausar_programa();
        return;
    }

    printf("Nome para a imagem no banco: ");
    if (fgets(nome_imagem, sizeof(nome_imagem), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_imagem[strcspn(nome_imagem, "\n")] = '\0';

    /* VALIDACAO: Nome nao pode ser vazio */
    if (strlen(nome_imagem) == 0)
    {
        printf("ERRO: Nome da imagem nao pode ser vazio!\n");
        pausar_programa();
        return;
    }
    
    limiar = ler_inteiro_validado("Limiar para binarizacao (0-255): ");
    
    /* VALIDACAO: Limiar deve estar no intervalo valido para PGM */
    if (limiar < 0 || limiar > 255)
    {
        printf("ERRO: Limiar deve estar entre 0 e 255!\n");
        pausar_programa();
        return;
    }
    if (inserir_imagem(banco_global, nome_arquivo, nome_imagem, limiar))
    {
        printf("\nSUCESSO: Imagem '%s' inserida no banco!\n", nome_imagem);
        printf("Limiar aplicado: %d\n", limiar);
        printf("A imagem foi comprimida e armazenada com sucesso.\n");
    }
    else
    {
        printf("\nERRO: Falha ao inserir a imagem no banco.\n");
    }
    pausar_programa();
}

/*
 * Processa insercao de imagem com multiplos limiares.
 * REQUISITO EXCLUSIVO DO TRABALHO 2: Facilita criacao de bancos maiores
 * para testar adequadamente a Arvore-B com muitas entradas.
 * FUNCIONAMENTO:
 *   1. Carrega uma unica imagem PGM
 *   2. Usuario fornece N limiares diferentes
 *   3. Para cada limiar, cria versao binarizada separada
 *   4. Insere N registros no banco (mesmo nome, limiares diferentes)
 * EXEMPLO: venus.pgm com limiares [50, 100, 150, 200] gera 4 entradas
 * na Arvore-B: (venus,50), (venus,100), (venus,150), (venus,200)
 */
void processar_inserir_multiplos_limiares()
{
    printf("\nOPCAO 2 DIGITADA: INSERIR COM MULTIPLOS LIMIARES\n");
    printf("Insere uma imagem PGM com varios limiares de uma vez.\n");
    char nome_arquivo[256];
    char nome_imagem[256];
    int num_limiares;
    printf("\nArquivo PGM na pasta data/ (ex: foto.pgm): ");
    if (fgets(nome_arquivo, sizeof(nome_arquivo), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_arquivo[strcspn(nome_arquivo, "\n")] = '\0';

    if (strlen(nome_arquivo) == 0)
    {
        printf("Nome de arquivo invalido!\n");
        pausar_programa();
        return;
    }

    printf("Nome para a imagem no banco: ");
    if (fgets(nome_imagem, sizeof(nome_imagem), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_imagem[strcspn(nome_imagem, "\n")] = '\0';

    if (strlen(nome_imagem) == 0)
    {
        printf("ERRO: Nome da imagem nao pode ser vazio!\n");
        pausar_programa();
        return;
    }

    num_limiares = ler_inteiro_validado("Quantos limiares deseja aplicar? ");
    if (num_limiares <= 0 || num_limiares > 256)
    {
        printf("Numero de limiares deve ser entre 1 e 256!\n");
        pausar_programa();
        return;
    }

    int *limiares = malloc(num_limiares * sizeof(int));
    if (!limiares)
    {
        fprintf(stderr, "Erro ao alocar memoria!\n");
        pausar_programa();
        return;
    }

    printf("\nDigite os %d limiares (0-255):\n", num_limiares);
    for (int i = 0; i < num_limiares; i++)
    {
        char prompt[50];
        snprintf(prompt, sizeof(prompt), "Limiar %d: ", i + 1);
        limiares[i] = ler_inteiro_validado(prompt);

        if (limiares[i] < 0 || limiares[i] > 255)
        {
            printf("ERRO: Limiar deve estar entre 0 e 255!\n");
            free(limiares);
            pausar_programa();
            return;
        }
    }

    if (inserir_imagem_multiplos_limiares(banco_global, nome_arquivo, nome_imagem, limiares, num_limiares))
    {
        printf("\nSUCESSO: Multiplas versoes inseridas!\n");
    }
    else
    {
        printf("\nERRO: Falha ao inserir as imagens.\n");
    }
    free(limiares);
    pausar_programa();
}

/*
 * Processa remocao de imagem do banco.
 * Solicita nome e limiar da imagem a remover.
 * REMOCAO FISICA NA ARVORE-B:
 *   - Remove a chave (nome, limiar) da Arvore-B usando algoritmo de remocao
 *     com redistribuicao e concatenacao quando necessario
 *   - Dados fisicos permanecem em banco.dat ate compactacao ser executada
 *   - Remocao fisica imediata na estrutura da arvore (nao usa marcadores)
 * IMPORTANTE: Espaco em disco so e liberado apos compactacao!
 */
void processar_remover_imagem()
{
    printf("\nOPCAO 3 DIGITADA: REMOVER IMAGEM\n");
    printf("Remove uma imagem do banco (dados permanecem ate compactacao).\n");

    // Mostrar imagens disponiveis antes de remover
    printf("\nImagens no banco:\n");
    listar_imagens(banco_global);

    char nome_imagem[256];
    int limiar;
    printf("\nNome da imagem (ex: venus): ");
    if (fgets(nome_imagem, sizeof(nome_imagem), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_imagem[strcspn(nome_imagem, "\n")] = '\0';

    if (strlen(nome_imagem) == 0)
    {
        printf("ERRO: Nome da imagem nao pode ser vazio!\n");
        pausar_programa();
        return;
    }

    limiar = ler_inteiro_validado("Limiar (0-255): ");
    
    /* VALIDACAO: Limiar deve estar no intervalo valido */
    if (limiar < 0 || limiar > 255)
    {
        printf("ERRO: Limiar deve estar entre 0 e 255!\n");
        pausar_programa();
        return;
    }
    
    if (remover_imagem(banco_global, nome_imagem, limiar))
    {
        printf("\nSUCESSO: Imagem '%s' (limiar %d) removida.\n", nome_imagem, limiar);
    }
    else
    {
        printf("\nERRO: Imagem nao encontrada ou ja foi removida.\n");
    }
    pausar_programa();
}

/*
 * Processa recuperacao de imagem do banco.
 * Busca na Arvore-B, descomprime RLE e salva como PGM.
 * FLUXO DE RECUPERACAO:
 *   1. Usuario fornece: nome_imagem, limiar
 *   2. Busca chave (nome, limiar) na Arvore-B - O(log n)
 *   3. Se encontrada, obtem offset do registro em banco.dat
 *   4. Faz fseek para offset e le dados comprimidos (acesso direto)
 *   5. Descomprime RLE reconstruindo matriz de pixels
 *   6. Salva como arquivo PGM na pasta output/
 * EFICIENCIA: Busca O(log n) com acesso direto por offset O(1)
 */
void processar_recuperar_imagem()
{
    printf("\nOPCAO 4 DIGITADA: RECUPERAR IMAGEM\n");
    printf("Extrai uma imagem do banco e salva como arquivo PGM na pasta output.\n");

    // Mostrar imagens disponiveis antes de recuperar
    printf("\nImagens no banco:\n");
    listar_imagens(banco_global);

    char nome_imagem[256];
    char nome_saida[256];
    int limiar;

    printf("\nNome da imagem no banco: ");
    if (fgets(nome_imagem, sizeof(nome_imagem), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_imagem[strcspn(nome_imagem, "\n")] = '\0';

    if (strlen(nome_imagem) == 0)
    {
        printf("Nome invalido!\n");
        pausar_programa();
        return;
    }

    limiar = ler_inteiro_validado("Limiar: ");

    printf("Nome do arquivo de saida (pasta output/): ");
    if (fgets(nome_saida, sizeof(nome_saida), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        pausar_programa();
        return;
    }
    nome_saida[strcspn(nome_saida, "\n")] = '\0';

    if (strlen(nome_saida) == 0)
    {
        printf("Nome de saida invalido!\n");
        pausar_programa();
        return;
    }

    if (recuperar_imagem(banco_global, nome_imagem, limiar, nome_saida))
    {
        printf("\nSUCESSO: Imagem recuperada e salva em '%s'\n", nome_saida);
        printf("A imagem esta em formato binario conforme a limiarizacao aplicada.\n");
    }
    else
    {
        printf("\nERRO: Falha ao recuperar a imagem.\n");
        printf("Verifique: nome correto, limiar correto, ou se a imagem foi removida.\n");
    }

    pausar_programa();
}

/*
 * Lista todas as imagens armazenadas no banco.
 * Usa percurso em ordem (in-order traversal) da Arvore-B.
 * ORDENACAO AUTOMATICA: O percurso em ordem garante que imagens aparecem
 * ordenadas primeiro por nome (alfabeticamente), depois por limiar (numericamente).
 * Propriedade intrinseca da Arvore-B: percurso em ordem produz lista ordenada.
 */
void processar_listar_imagens()
{
    printf("\nOPCAO 5 DIGITADA: LISTAR IMAGENS\n");
    printf("Exibe todas as imagens armazenadas no banco com suas informacoes.\n");
    listar_imagens(banco_global);
    pausar_programa();
}

/*
 * Processa compactacao do banco de dados.
 * Reorganiza arquivo banco.dat removendo espacos de imagens removidas.
 * Usa percurso da Arvore-B para determinar ordem dos registros validos.
 * ALGORITMO:
 *   1. Percorre Arvore-B em ordem coletando todos os registros validos
 *   2. Cria arquivo temporario banco_temp.dat
 *   3. Copia cada registro valido sequencialmente (sem gaps)
 *   4. Atualiza offsets na Arvore-B para novas posicoes
 *   5. Substitui arquivo antigo pelo novo
 * IMPORTANTE: Operacao irreversivel! Dados removidos sao perdidos permanentemente.
 */
void processar_compactar_banco()
{
    printf("\nOPCAO 6 DIGITADA: COMPACTAR BANCO\n");
    printf("Remove fisicamente as imagens marcadas para remocao, liberando espaco.\n");
    printf("ATENCAO: Esta operacao e irreversivel apos confirmada.\n");

    printf("\nEsta operacao reorganiza o arquivo de dados,\n");
    printf("removendo espacos de imagens excluidas.\n");
    printf("\nDeseja continuar? (1=SIM, 0=NAO): ");

    int confirma = ler_inteiro_validado("");

    if (confirma != 1)
    {
        printf("Operacao cancelada.\n");
        pausar_programa();
        return;
    }

    if (compactar_banco(banco_global))
    {
        printf("\nSUCESSO: Compactacao concluida!\n");
    }
    else
    {
        printf("\nERRO: Falha na compactacao do banco.\n");
    }

    pausar_programa();
}

/*
 * Processa criacao de imagem media.
 * Gera imagem media de multiplas versoes com diferentes limiares.
 * ALGORITMO DE RECONSTRUCAO:
 *   1. Usuario fornece nome da imagem (ex: "venus")
 *   2. Busca TODAS as versoes com esse nome na Arvore-B (diferentes limiares)
 *   3. Carrega e descomprime cada versao
 *   4. Calcula media pixel por pixel: I_media = (1/n) * Σ(I_k)
 *   5. Salva resultado como PGM em tons de cinza
 * QUALIDADE: Quanto mais versoes (limiares diferentes), melhor a aproximacao
 * da imagem original em escala de cinza.
 */
void processar_imagem_media()
{
    printf("\nOPCAO 7 DIGITADA: IMAGEM MEDIA\n");
    printf("Reconstroi imagem original aproximada combinando versoes com diferentes limiares.\n");
    printf("Requer pelo menos 2 versoes da mesma imagem no banco.\n");

    // Mostrar imagens disponiveis antes de pedir o nome
    printf("\nImagens no banco:\n");
    listar_imagens(banco_global);

    char nome_imagem[256];
    char nome_saida[256];

    printf("\nNome da imagem (busca todas as versoes): ");
    if (fgets(nome_imagem, sizeof(nome_imagem), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        return;
    }
    nome_imagem[strcspn(nome_imagem, "\n")] = '\0';

    if (strlen(nome_imagem) == 0)
    {
        printf("Nome invalido!\n");
        return;
    }

    printf("Nome do arquivo de saida (pasta output/, ex: imagem.pgm): ");
    if (fgets(nome_saida, sizeof(nome_saida), stdin) == NULL)
    {
        printf("\nEOF detectado. Cancelando operacao.\n");
        return;
    }
    nome_saida[strcspn(nome_saida, "\n")] = '\0';

    if (strlen(nome_saida) == 0)
    {
        printf("Nome de saida invalido!\n");
        return;
    }

    // Verifica se tem extensao .pgm
    if (strstr(nome_saida, ".pgm") == NULL)
    {
        printf("ATENCAO: O nome deve terminar com .pgm\n");
        return;
    }

    if (criar_imagem_media_banco(banco_global, nome_imagem, nome_saida))
    {
        printf("\nSUCESSO: Imagem media criada!\n");
        printf("Arquivo salvo: 'output/%s'\n", nome_saida);
    }
    else
    {
        printf("\nERRO: Nao foi possivel criar a imagem media.\n");
    }
}

/*
 * Exibe estatisticas sobre a estrutura da Arvore-B.
 * Mostra informacoes como numero de paginas, altura, estado da raiz, etc.
 * Util para debugging e analise de performance da estrutura.
 * METRICAS EXIBIDAS:
 *   - RRN da raiz (sempre 0)
 *   - Numero total de paginas alocadas
 *   - Raiz sempre virtualizada em RAM (noRaizRAM)
 *   - Numero de chaves na raiz
 *   - Se raiz e folha (indica altura da arvore)
 */
void processar_estatisticas()
{
    BTree_Estatisticas();
    pausar_programa();
}

/*
 * Processa opcao de imprimir conteudo das paginas da Arvore-B.
 * Exibe o conteudo de cada pagina do arquivo btree.idx mostrando as chaves.
 * REQUISITO DO PROFESSOR: Funcao adicional para visualizar estrutura fisica da arvore.
 * Util para entender splits, reorganizacoes e distribuicao de chaves nas paginas.
 */
void processar_imprimir_paginas()
{
    printf("\nOPCAO 9 DIGITADA: IMPRIMIR PAGINAS DA ARVORE\n");
    printf("Exibe o conteudo de cada pagina da Arvore-B.\n\n");
    BTree_Imprimir_Paginas();
    pausar_programa();
}

/*
 * Le um numero inteiro do usuario com validacao robusta.
 * Repete ate obter entrada valida ou detectar EOF (Ctrl+D/Ctrl+Z).
 * TRATAMENTO DE ERROS:
 *   - Verifica se fgets retornou NULL (EOF ou erro)
 *   - Usa strtol para conversao segura (detecta caracteres invalidos)
 *   - Retorna -1 em caso de EOF para diferenciar de entrada valida
 * PARAMETRO prompt: Mensagem exibida ao usuario
 * RETORNO: Numero inteiro valido ou -1 se EOF
 */
int ler_inteiro_validado(const char *prompt)
{
    char buffer[256];
    int valor;

    while (1)
    {
        if (strlen(prompt) > 0)
        {
            printf("%s", prompt);
        }

        if (fgets(buffer, sizeof(buffer), stdin) == NULL)
        {
            printf("\nEOF detectado. Retornando ao menu...\n");
            return -1; // Retorna -1 para indicar EOF (nao e opcao valida)
        }

        // Remove newline
        buffer[strcspn(buffer, "\n")] = '\0';

        // Se string vazia, pede novamente
        if (strlen(buffer) == 0)
        {
            printf("Entrada vazia! Digite um numero inteiro.\n");
            continue;
        }

        // Tenta converter para inteiro
        char *endptr;
        valor = (int)strtol(buffer, &endptr, 10);

        // Verifica se conversao foi bem sucedida
        if (endptr != buffer && *endptr == '\0')
        {
            return valor;
        }

        printf("Entrada invalida! Digite um numero inteiro.\n");
    }
}

/*
 * Limpa buffer de entrada para evitar leituras incorretas.
 * Descarta todos os caracteres ate encontrar newline ou EOF.
 * Essencial apos usar scanf para evitar que caracteres residuais
 * sejam lidos pela proxima chamada de fgets.
 */
void limpar_buffer()
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

/*
 * Pausa execucao aguardando usuario pressionar Enter.
 * Garante que mensagens sejam lidas antes de limpar tela com novo menu.
 * TRATAMENTO DE EOF: Detecta Ctrl+D/Ctrl+Z e exibe mensagem apropriada
 * ao inves de crashar com segmentation fault.
 */
void pausar_programa()
{
    printf("\nPressione ENTER para continuar...");
    fflush(stdout);

    /* Consome todos os caracteres ate encontrar '\n' (incluindo o '\n')
     * Se buffer ja estiver vazio, o primeiro getchar() espera o ENTER do usuario */
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;

    /* Se encontrou EOF, avisa */
    if (c == EOF)
    {
        printf("\nEOF detectado.\n");
    }
}
