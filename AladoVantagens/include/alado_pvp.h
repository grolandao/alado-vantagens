/* alado_pvp.h: a consulta rápida do alado-pvp, para outro módulo em C ou C++. Copie este arquivo para o seu.
 *
 *   const auto* p = servico<AladoPvp>("pvp", ALADO_PVP_VERSAO);      // nulo: o alado-pvp não está ligado
 *   if (p && p->impede(uid.c_str(), ALADO_PVP_TELEPORTE) > 0) return; // em combate: o dono do servidor não deixa teleportar
 *
 * Só na thread do jogo. uid e id de guilda: 32 letras hexadecimais. Dá para chamar em todo golpe: não passa por JSON.
 * Com a parte desligada no config.json, a resposta é sempre "não" (0).
 */
#ifndef ALADO_PVP_H
#define ALADO_PVP_H

#include <stddef.h>
#include <stdint.h>

#define ALADO_PVP_VERSAO 1

/* O que o combate pode impedir (a lista "impede" do config.json) */
enum { ALADO_PVP_TELEPORTE = 0, ALADO_PVP_VIAGEM_RAPIDA = 1, ALADO_PVP_ITEM_DE_RETORNO = 2, ALADO_PVP_FUGA = 3 };

/* Quem leva o golpe */
enum { ALADO_PVP_JOGADOR = 0, ALADO_PVP_PAL_EM_CAMPO = 1, ALADO_PVP_PAL_DE_BASE = 2 };

/* As partes do config.json */
enum { ALADO_PVP_PARTE_INICIANTE = 0, ALADO_PVP_PARTE_NIVEL = 1, ALADO_PVP_PARTE_AGRESSOR = 2, ALADO_PVP_PARTE_COMBATE = 3, ALADO_PVP_PARTE_PROTECAO = 4, ALADO_PVP_PARTE_GUILDA = 5 };

/* Por que não pode. 0 = pode */
enum
{
    ALADO_PVP_PODE = 0,
    ALADO_PVP_ALVO_PROTEGIDO = 1,     /* acabou de teleportar, de entrar ou de renascer */
    ALADO_PVP_ATACANTE_PROTEGIDO = 2, /* idem, com "atacar": "barra" */
    ALADO_PVP_MESMA_GUILDA = 3,
    ALADO_PVP_ALIADO = 4,
    ALADO_PVP_ALVO_INICIANTE = 5,
    ALADO_PVP_ATACANTE_INICIANTE = 6,
    ALADO_PVP_DONO_DESCONHECIDO = 7,
    ALADO_PVP_ZONA = 8, /* quem barra é o alado-zonas */
    ALADO_PVP_MODO = 9, /* quem barra é o alado-modos */
    ALADO_PVP_NIVEL = 10 /* o alvo está muitos níveis abaixo */
};

typedef struct AladoPvpEstado
{
    int32_t em_combate; /* segundos que faltam; 0 = não */
    int32_t agressor;   /* idem: bateu em alguém há pouco */
    int32_t protegido;  /* idem: acabou de chegar */
    int32_t iniciante;  /* 1 = sim */
    int32_t nivel;      /* 0 = ainda não li */
} AladoPvpEstado;

/* segundos > 0: o jogador acabou de entrar em combate; 0: o combate dele acabou. Não pode lançar exceção */
typedef void (*AladoPvpOuvinte)(const char* uid, int32_t segundos, void* meu);

typedef struct AladoPvp
{
    uint32_t tamanho; /* sizeof(AladoPvp) de quem publicou */
    /* Pode bater? Conta as regras daqui e, se estiverem ligados, a zona e o modo. alvo = ALADO_PVP_JOGADOR...
       No ALADO_PVP_PAL_DE_BASE a vítima é o id da guilda dona. "" = desconhecido. Devolve ALADO_PVP_PODE ou o motivo */
    int32_t (*pode_ferir)(const char* atacante, const char* vitima, int32_t alvo);
    /* Segundos que faltam; 0 = fora de combate. Quem saiu do jogo continua até o prazo, e quem caiu, até levantar ou renascer */
    int32_t (*em_combate)(const char* uid);
    int32_t (*impede)(const char* uid, int32_t o_que); /* segundos em que o combate ainda impede isto; 0 = pode */
    /* Segundos em que uid ainda é agressor de "contra" (ele, ou a guilda dele, pode revidar). contra nulo = de qualquer um */
    int32_t (*agressor)(const char* uid, const char* contra);
    int32_t (*protegido)(const char* uid); /* segundos sem levar dano que faltam; 0 = nenhum */
    int32_t (*iniciante)(const char* uid); /* 1 = as regras de iniciante valem para ele */
    int32_t (*estado)(const char* uid, AladoPvpEstado* destino); /* 1 = está no servidor; 0 = não está, e destino vem zerado */
    /* Vou teleportar este jogador agora, por ordem do servidor. destino = x, y, z em centímetros, ou nulo.
       Só é preciso para quem NÃO usa a ação jogador.teleportar do core. Veja docs/integrar.md */
    void (*vai_teleportar)(const char* uid, const double* destino);

    /* Desde o 1.1.0. Antes de usar, confira: ALADO_PVP_TEM(p, ouvir_combate) */
    int32_t (*parte_ligada)(int32_t parte); /* 1 = o dono do servidor ligou esta parte. Pode mudar com o servidor no ar */
    /* Avisa na hora, dentro do próprio golpe. Não repete a cada golpe que renova o prazo. Uma vez por módulo, em iniciar(). 1 = ouvindo */
    int32_t (*ouvir_combate)(AladoPvpOuvinte f, void* meu);
} AladoPvp;

/* 1 = o alado-pvp que está ligado tem esta função. Com um mais velho que o seu cabeçalho, ler o campo sem conferir é ler lixo */
#define ALADO_PVP_TEM(p, campo) ((p) && (p)->tamanho >= (uint32_t)(offsetof(AladoPvp, campo) + sizeof((p)->campo)))

#endif
