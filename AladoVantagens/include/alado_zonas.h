/* alado_zonas.h: a consulta rápida do alado-zonas, para outro módulo em C ou C++. Copie este arquivo para o seu.
 *
 *   const auto* z = servico<AladoZonas>("zonas", ALADO_ZONAS_VERSAO);   // nulo: o alado-zonas não está ligado
 *   if (z && z->pvp_entre(atacante, vitima) == ALADO_ZONAS_LIBERADO) return; // ali todos podem lutar
 *
 * Só na thread do jogo. uid: 32 letras hexadecimais. Coordenadas do jogo, em centímetros. Dá para chamar em todo golpe:
 * não passa por JSON, e olha só as zonas perto do ponto.
 *
 * O serviço só cresce no fim, e a versão continua 1: o alado-zonas do servidor pode ser mais antigo que este cabeçalho. Antes de usar uma função
 * que não é da 1.0.0, pergunte se ela existe:
 *
 *   AladoZonaRecusa r = {};
 *   r.tamanho = sizeof(r);
 *   if (z && ALADO_ZONAS_TEM(z, pode_entrar) && !z->pode_entrar(uid, x, y, zz, &r)) avisar(uid, r.texto); // a zona de lá o levaria de volta
 */
#ifndef ALADO_ZONAS_H
#define ALADO_ZONAS_H

#include <stddef.h>
#include <stdint.h>

#define ALADO_ZONAS_VERSAO 1

enum { ALADO_ZONAS_NORMAL = 0, ALADO_ZONAS_PROIBIDO = 1, ALADO_ZONAS_LIBERADO = 2 };
enum { ALADO_ZONAS_TODOS = 0, ALADO_ZONAS_NINGUEM = 1, ALADO_ZONAS_ADMIN = 2, ALADO_ZONAS_DONO = 3 };

typedef struct AladoZona
{
    char id[33];
    char nome[161];
    int32_t pvp;       /* ALADO_ZONAS_NORMAL, _PROIBIDO ou _LIBERADO */
    int32_t construir; /* ALADO_ZONAS_TODOS, _NINGUEM ou _ADMIN */
    int32_t montar, pal, desgaste; /* 1 = como no jogo; 0 = a zona proíbe */
} AladoZona;

/* Por que alguém não pode entrar. Também só cresce no fim: quem chama põe em "tamanho" o sizeof dele, e recebe até ali */
typedef struct AladoZonaRecusa
{
    uint32_t tamanho;  /* sizeof(AladoZonaRecusa) de quem chama, antes de chamar */
    int32_t nivel;     /* o nível que a zona pede; 0 = nenhum */
    char id[33];       /* a zona */
    char nome[161];
    char motivo[16];   /* "fechada", "admin", "nivel" ou "vencer" */
    char porque[512];  /* o motivo por escrito, para pôr na sua frase: "precisa do nível 60" */
    char texto[1024];  /* a frase inteira, a mesma que a zona mostra: "Você não pode entrar em Alta: precisa do nível 60." Nunca vazia */
} AladoZonaRecusa;

typedef struct AladoZonas
{
    uint32_t tamanho;                                                    /* sizeof(AladoZonas) de quem publicou */
    int32_t (*zona_em)(double x, double y, double z, AladoZona* destino); /* 1 = há uma zona ali. destino pode ser nulo */
    int32_t (*zona_do_jogador)(const char* uid, AladoZona* destino);      /* onde ele está agora. 0 = em nenhuma, ou sem corpo */
    int32_t (*pvp_entre)(const char* atacante, const char* vitima);       /* proibido: um dos dois está em zona sem PvP. liberado: os dois em zona liberada */
    int32_t (*tem_etiqueta)(const char* id, const char* etiqueta);        /* 1 = a zona ligada tem a etiqueta */
    int32_t (*desmontar_em)(double x, double y, double z);                /* quem desmonta o que está ali: ALADO_ZONAS_TODOS (também fora de zona), _DONO, _ADMIN ou _NINGUEM */
    /* da 1.1.0 em diante */
    int32_t (*pode_entrar)(const char* uid, double x, double y, double z, AladoZonaRecusa* destino); /* a pessoa pode entrar na zona que há ali? 1 = pode, ou não há zona, ou não dá para saber (fora do servidor). 0 = seria levada de volta. destino pode ser nulo, e só é escrito com 0 */
} AladoZonas;

/* 1 = o alado-zonas ligado tem a função. z: o ponteiro que o servico() devolveu, e não nulo */
#define ALADO_ZONAS_TEM(z, funcao) ((z)->tamanho >= offsetof(AladoZonas, funcao) + sizeof((z)->funcao))

#endif
