/* alado_modos.h: a consulta rápida do alado-modos, para outro módulo em C ou C++. Copie este arquivo para o seu.
 *
 *   const auto* m = servico<AladoModos>("modos", ALADO_MODOS_VERSAO);   // nulo: o alado-modos não está ligado
 *   if (m && !m->pode_ferir(atacante, vitima)) c.cancelar();
 *
 * Só na thread do jogo. uid e id de guilda: 32 letras hexadecimais. Dá para chamar em todo golpe: não passa por JSON.
 * Quem prefere, usa as ações modos.pode_ferir e modos.pode_raidar, que respondem o mesmo com o motivo.
 */
#ifndef ALADO_MODOS_H
#define ALADO_MODOS_H

#include <stddef.h>
#include <stdint.h>

#define ALADO_MODOS_VERSAO 1

/* --- O que cai na próxima morte, a pedido de outro módulo (desde o alado-modos 1.2.0). O guia está em docs/integrar.md --- */

/* O que cai: os valores do jogo (DeathPenalty), do menor para o maior */
enum { ALADO_MODOS_CAI_NADA = 0, ALADO_MODOS_CAI_ITENS = 1, ALADO_MODOS_CAI_ITENS_E_EQUIPAMENTO = 2, ALADO_MODOS_CAI_TUDO = 3 };

/* Como o pedido se junta com o que já ia cair */
enum { ALADO_MODOS_NO_MAXIMO = 0, /* cai o menor dos dois: o pedido nunca piora a morte de ninguém */
       ALADO_MODOS_EXATAMENTE = 1 /* cai o que o pedido diz */ };

/* As respostas de pedir_queda */
enum { ALADO_MODOS_ACEITO = 1,
       ALADO_MODOS_JA_USADO = 2,     /* esta chave já gastou as mortes dela, talvez antes de um reinício: anote do seu lado e chame largar_queda */
       ALADO_MODOS_PEDIDO_RUIM = 0,  /* um campo está errado */
       ALADO_MODOS_SEM_COMO = -1     /* o dono do servidor desligou "aceitar_pedidos_de_queda", ou o jogo mudou e a troca não funciona */ };

typedef struct AladoModosQueda
{
    uint32_t tamanho;   /* sizeof(AladoModosQueda) */
    const char* quem;   /* o nome do seu módulo: "vantagens" */
    const char* uid;    /* o jogador. Não precisa estar no servidor */
    const char* chave;  /* o seu nome para este pedido, de 1 a 64 letras. Um por compra ou ativação, sem repetir: "intacto-1767225600" */
    int32_t cai;        /* ALADO_MODOS_CAI_... */
    int32_t como;       /* ALADO_MODOS_NO_MAXIMO ou ALADO_MODOS_EXATAMENTE */
    int32_t prioridade; /* entre pedidos do mesmo jogador, o maior vence. De fábrica, 0 */
    int32_t mortes;     /* quantas mortes ele vale; 1 = só a próxima; 0 = todas, até acabar o tempo */
    int32_t segundos;   /* por quanto tempo vale; 0 = sem prazo. Com mortes e prazo, acaba no que vier primeiro */
} AladoModosQueda;

typedef struct AladoModosQuedaSituacao
{
    int32_t valendo;  /* 1 = ainda vale para a próxima morte */
    int32_t usadas;   /* mortes que ele já gastou. Fica gravado: sobrevive ao reinício */
    int32_t falta_s;  /* segundos que faltam; 0 = sem prazo, ou acabou */
} AladoModosQuedaSituacao;

typedef struct AladoModos
{
    uint32_t tamanho;                                                                /* sizeof(AladoModos) de quem publicou */
    int32_t (*pode_ferir)(const char* atacante, const char* vitima);                 /* uids; "" = desconhecido. 1 = pode. Conta as exceções */
    int32_t (*pode_raidar)(const char* atacante, const char* guilda);                /* uid e id da guilda dona da base. 1 = pode */
    int32_t (*modo_do_jogador)(const char* uid, char destino[33]);                   /* id do modo. 1 = conhece o jogador; 0 = é o padrão */
    int32_t (*modo_da_guilda)(const char* guilda, char destino[33]);
    int32_t (*em_combate)(const char* uid);                                          /* segundos que faltam; 0 = fora de combate */

    /* Desde o 1.2.0. Antes de usar, confira: ALADO_MODOS_TEM(m, largar_queda) */
    int32_t (*pedir_queda)(const AladoModosQueda* pedido);                           /* ALADO_MODOS_ACEITO... A mesma chave de novo troca o pedido */
    int32_t (*ver_queda)(const char* quem, const char* uid, const char* chave, AladoModosQuedaSituacao* destino); /* 1 = conhece o pedido */
    int32_t (*largar_queda)(const char* quem, const char* uid, const char* chave);   /* cancela e apaga o recibo. 1 = havia o que apagar */
} AladoModos;

/* 1 = o alado-modos que está ligado tem esta função. Com um mais velho que o seu cabeçalho, ler o campo sem conferir é ler lixo */
#define ALADO_MODOS_TEM(m, campo) ((m) && (m)->tamanho >= (uint32_t)(offsetof(AladoModos, campo) + sizeof((m)->campo)))

#endif
