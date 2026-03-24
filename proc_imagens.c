#include "interface_menu.h"
#include <stdio.h>

/*
 * MODULO: maic.c
 * RESPONSABILIDADE: Funcao principal do sistema de gerenciamento de imagens com Arvore-B.
 * Exibe informacoes iniciais sobre a estrutura de dados e inicia o loop principal.
 */
int main()
{
    printf("Inicializando sistema...\n");
    printf("\nIMPORTANTE: Certifique-se que existem as pastas:\n");
    printf("- 'data/' (para imagens PGM de entrada)\n");
    printf("- 'output/' (para imagens geradas)\n\n");
    /*
     * Como o programa funciona internamente:
     * O main chama executar_sistema() no interface_menu.c que primeiro inicializa
     * a Arvore-B (btree.idx) e o banco de dados (banco.dat).
     * Depois entra no loop do menu aguardando escolhas do usuario.
     * Cada opcao escolhida dispara chamadas entre os modulos na ordem:
     * interface_menu.c -> banco.c -> btree.c -> proc_imagens.c
     * Por exemplo, inserir imagem le o arquivo PGM, comprime com RLE, salva no
     * banco.dat e adiciona a chave (nome, limiar) na Arvore-B para acesso O(log n).
     * interface_menu.c: contem o menu com as opcoes que aparecem para o usuario
     * banco.c: onde acontece todo o gerenciamento das imagens (inserir, remover, buscar)
     * btree.c: implementa a Arvore-B de ordem 3 para indexacao eficiente
     * proc_imagens.c: responsavel por carregar, processar e comprimir as imagens PGM
     * Ao sair, o programa salva tudo e libera memoria retornando 0 (sucesso).
     */
    return executar_sistema();
}
