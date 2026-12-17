#ifndef MINIDROM_H
#define MINIDROM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <regex.h>

typedef enum {
    SV_IOK = 1 << 0,
    SV_NOK = 1 << 1,
    SV_POK = 1 << 2,
    SV_ROK = 1 << 3,
    SV_AVOK = 1 << 4,
    SV_HVOK = 1 << 5,
    SV_UNDEF = 1 << 6
} SvFlags;

typedef struct AV AV;
typedef struct HV HV;
typedef struct SV SV;

struct SV {
    SvFlags flags;
    int refcount;
    union {
        long iv;
        double nv;
        char* pv;
        void* rv;
        AV* av;
        HV* hv;
    } u;
};

struct AV {
    SV** elementos;
    int qtd;
    int cap;
};

typedef struct {
    char* chave;
    SV* valor;
} HashItem;

struct HV {
    HashItem* itens;
    int qtd;
    int cap_itens;
    int* baldes;
    int cap_baldes;
};

SV* sv_new_iv(long valor);
SV* sv_new_nv(double valor);
SV* sv_new_pv(const char* texto);
SV* sv_new_undef(void);
SV* sv_new_av(AV* av);
SV* sv_new_hv(HV* hv);

SV* sv_inc(SV* sv);
void sv_dec(SV* sv);

void sv_2iv(SV* sv);
void sv_2nv(SV* sv);
void sv_2pv(SV* sv);

AV* av_new();
void av_push(AV* av, SV* sv);
SV* av_get(AV* av, int indice);
void av_libera(AV* av);

HV* hv_new();
void hv_store(HV* hv, char* chave, SV* valor);
SV* hv_fetch(HV* hv, char* chave);
void hv_libera(HV* hv);

#endif

