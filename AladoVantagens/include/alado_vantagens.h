/* alado_vantagens.h: a consulta rápida do alado-vantagens, para outro módulo em C ou C++. Copie este arquivo para o seu.
 *
 *   const auto* v = servico<AladoVantagens>("vantagens", ALADO_VANTAGENS_VERSAO); // nulo: o alado-vantagens não está ligado
 *   if (v && v->sem_pvp(atacante.c_str())) c.cancelar();                          // quem não pode ser ferido não ataca a base dos outros
 *
 * Só na thread do jogo. uid: 32 letras hexadecimais. sem_pvp e tem cabem em todo golpe: não passam por JSON.
 * O serviço só cresce no fim, e a versão continua 1.
 */
#ifndef ALADO_VANTAGENS_H
#define ALADO_VANTAGENS_H

#include <stdint.h>

#define ALADO_VANTAGENS_VERSAO 1

enum { ALADO_VANTAGENS_SEM_PRAZO = -1 };

typedef struct AladoVantagens
{
    uint32_t tamanho; /* sizeof(AladoVantagens) de quem publicou */

    /* "Está protegido?" Segundos que faltam da vantagem de efeito sem_pvp que vale agora para ele; ALADO_VANTAGENS_SEM_PRAZO = vale sem prazo; 0 = nenhuma.
       Serve para uid fora do servidor. Diferente de 0 = não deveria poder ferir jogador nem atacar base */
    int32_t (*sem_pvp)(const char* uid);

    /* O mesmo, de uma vantagem pelo id (o nome do arquivo). Só as que duram: guardar_itens e sem_pvp */
    int32_t (*tem)(const char* uid, const char* vantagem);

    /* Dá a vantagem, sem custo nem regra. segundos: 0 = o do arquivo, ALADO_VANTAGENS_SEM_PRAZO = sem prazo. Se já está ligada, soma.
       A que vale na hora (voltar_ao_corpo, achar_matador) vira um uso de graça. 1 = deu */
    int32_t (*dar)(const char* uid, const char* vantagem, int32_t segundos);

    /* 1 = tinha, e não tem mais */
    int32_t (*tirar)(const char* uid, const char* vantagem);
} AladoVantagens;

#endif
