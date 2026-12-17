#include "minidrom.h"
#include <ctype.h>
#include <setjmp.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
#include <limits.h>
#include <fcntl.h>

#if defined(__GNUC__)
#define MINIDROM_NORETURN __attribute__((noreturn))
#define MINIDROM_NOINLINE __attribute__((noinline))
#else
#define MINIDROM_NORETURN
#define MINIDROM_NOINLINE
#endif

#define MINIDROM_VERSION "0.2.2"

#if defined(__GNUC__)
#define MINIDROM_COMPILER "GCC " __VERSION__
#else
#define MINIDROM_COMPILER "compilador desconhecido"
#endif

#if defined(__linux__)
#define MINIDROM_PLATFORM "linux"
#elif defined(__APPLE__)
#define MINIDROM_PLATFORM "darwin"
#elif defined(_WIN32)
#define MINIDROM_PLATFORM "windows"
#else
#define MINIDROM_PLATFORM "unix"
#endif

// ==========================================
// VALORES (SV), ARRAYS (AV) E HASHES (HV)
// ==========================================

static int ctx_linha = 1;
static int ctx_coluna = 1;
static const char* ctx_operador = "?";
static int capturas_estao_limpas = 1;

static void erro_local(int linha, int coluna, const char* formato, ...) MINIDROM_NORETURN;
static void aviso_local(int linha, int coluna, const char* formato, ...);
static void compilar_regex(regex_t* re, const char* padrao, int icase);

static char* sv_str(SV* sv);
static SV* sv_copiar(SV* src);

static void* xmalloc(size_t n) {
    void* p = (malloc)(n ? n : 1);
    if (!p) erro_local(ctx_linha, ctx_coluna, "falha de alocação de memória");
    return p;
}

static void* xrealloc(void* ptr, size_t n) {
    void* p = (realloc)(ptr, n ? n : 1);
    if (!p) erro_local(ctx_linha, ctx_coluna, "falha de alocação de memória");
    return p;
}

static char* xstrdup(const char* s) {
    char* p = (strdup)(s ? s : "");
    if (!p) erro_local(ctx_linha, ctx_coluna, "falha de alocação de memória");
    return p;
}

#define malloc xmalloc
#define realloc xrealloc
#define strdup xstrdup

MINIDROM_NOINLINE SV* sv_new_iv(long valor) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_IOK;
    sv->refcount = 1;
    sv->u.iv = valor;
    return sv;
}

SV* sv_new_nv(double valor) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_NOK;
    sv->refcount = 1;
    sv->u.nv = valor;
    return sv;
}

SV* sv_new_pv(const char* texto) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_POK;
    sv->refcount = 1;
    sv->u.pv = strdup(texto ? texto : "");
    return sv;
}

static SV* sv_new_pv_dono(char* texto) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_POK;
    sv->refcount = 1;
    sv->u.pv = texto;
    return sv;
}

SV* sv_new_av(AV* av) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_AVOK;
    sv->refcount = 1;
    sv->u.av = av;
    return sv;
}

SV* sv_new_hv(HV* hv) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_HVOK;
    sv->refcount = 1;
    sv->u.hv = hv;
    return sv;
}

SV* sv_new_undef(void) {
    SV* sv = malloc(sizeof(SV));
    sv->flags = SV_UNDEF;
    sv->refcount = 1;
    return sv;
}

SV* sv_inc(SV* sv) {
    if (!sv) return NULL;
    sv->refcount++;
    return sv;
}

void sv_dec(SV* sv) {
    if (!sv) return;
    if (--sv->refcount > 0) return;
    if (sv->flags & SV_POK) free(sv->u.pv);
    if (sv->flags & SV_AVOK) av_libera(sv->u.av);
    if (sv->flags & SV_HVOK) hv_libera(sv->u.hv);
    free(sv);
}

static int texto_e_numerico(const char* texto) {
    char* fim = NULL;
    strtod(texto, &fim);
    while (isspace((unsigned char)*fim)) fim++;
    return fim != texto && *fim == '\0';
}

void sv_2iv(SV* sv) {
    if (!sv || (sv->flags & SV_IOK)) return;
    if (sv->flags & SV_UNDEF) {
        aviso_local(ctx_linha, ctx_coluna,
                    "valor undef usado em operação numérica '%s'", ctx_operador);
        sv->u.iv = 0;
        return;
    }
    long valor;
    if (sv->flags & SV_NOK) valor = (long)sv->u.nv;
    else if (sv->flags & SV_POK) {
        if (!texto_e_numerico(sv->u.pv))
            aviso_local(ctx_linha, ctx_coluna,
                        "argumento \"%s\" não é numérico em operação '%s'",
                        sv->u.pv, ctx_operador);
        valor = atol(sv->u.pv);
        free(sv->u.pv);
    } else if (sv->flags & SV_AVOK) valor = sv->u.av->qtd;
    else if (sv->flags & SV_HVOK) valor = sv->u.hv->qtd;
    else valor = 0;
    sv->u.iv = valor;
    sv->flags = SV_IOK;
}

void sv_2nv(SV* sv) {
    if (!sv || (sv->flags & SV_NOK)) return;
    if (sv->flags & SV_UNDEF) {
        aviso_local(ctx_linha, ctx_coluna,
                    "valor undef usado em operação numérica '%s'", ctx_operador);
        sv->u.nv = 0.0;
        return;
    }
    double valor;
    if (sv->flags & SV_IOK) valor = (double)sv->u.iv;
    else if (sv->flags & SV_POK) {
        if (!texto_e_numerico(sv->u.pv))
            aviso_local(ctx_linha, ctx_coluna,
                        "argumento \"%s\" não é numérico em operação '%s'",
                        sv->u.pv, ctx_operador);
        valor = atof(sv->u.pv);
        free(sv->u.pv);
    } else if (sv->flags & SV_AVOK) valor = (double)sv->u.av->qtd;
    else if (sv->flags & SV_HVOK) valor = (double)sv->u.hv->qtd;
    else valor = 0.0;
    sv->u.nv = valor;
    sv->flags = SV_NOK;
}

void sv_2pv(SV* sv) {
    if (!sv || (sv->flags & SV_POK)) return;
    char* texto = sv_str(sv);
    sv->u.pv = texto;
    sv->flags = SV_POK;
}

static char* sv_str(SV* sv) {
    char buf[64];

    if (!sv) return strdup("");
    if (sv->flags & SV_UNDEF) {
        aviso_local(ctx_linha, ctx_coluna, "valor undef usado como string");
        return strdup("");
    }
    if (sv->flags & SV_POK) return strdup(sv->u.pv);
    if (sv->flags & SV_IOK) {
        snprintf(buf, sizeof(buf), "%ld", sv->u.iv);
        return strdup(buf);
    }
    if (sv->flags & SV_NOK) {
        double valor = sv->u.nv;
        double absoluto = valor < 0 ? -valor : valor;
        if (absoluto < 9007199254740992.0 && valor == (double)(long)valor)
            snprintf(buf, sizeof(buf), "%ld", (long)valor);
        else
            snprintf(buf, sizeof(buf), "%g", valor);
        return strdup(buf);
    }

    size_t cap = 64;
    size_t len = 0;
    char* out = malloc(cap);
    out[0] = '\0';

    if (sv->flags & SV_AVOK) {
        AV* av = sv->u.av;
        for (int i = 0; i < av->qtd; i++) {
            char* item = sv_str(av->elementos[i]);
            size_t n = strlen(item);
            size_t needed = len + n + 2;
            if (needed > cap) {
                while (needed > cap) cap *= 2;
                out = realloc(out, cap);
            }
            if (i > 0) out[len++] = ' ';
            memcpy(out + len, item, n);
            len += n;
            out[len] = '\0';
            free(item);
        }
    } else if (sv->flags & SV_HVOK) {
        HV* hv = sv->u.hv;
        for (int i = 0; i < hv->qtd; i++) {
            char* valor = sv_str(hv->itens[i].valor);
            size_t n = strlen(hv->itens[i].chave) + strlen(valor) + 5;
            size_t needed = len + n + 1;
            if (needed > cap) {
                while (needed > cap) cap *= 2;
                out = realloc(out, cap);
            }
            if (i > 0) out[len++] = ' ';
            len += sprintf(out + len, "%s => %s", hv->itens[i].chave, valor);
            free(valor);
        }
    }
    return out;
}

AV* av_new() {
    AV* av = malloc(sizeof(AV));
    av->elementos = NULL;
    av->qtd = 0;
    av->cap = 0;
    return av;
}

static void av_reservar(AV* av, int necessaria) {
    if (necessaria <= av->cap) return;
    int nova_cap = av->cap ? av->cap : 8;
    while (nova_cap < necessaria) nova_cap *= 2;
    av->elementos = realloc(av->elementos, nova_cap * sizeof(SV*));
    av->cap = nova_cap;
}

void av_push(AV* av, SV* sv) {
    av_reservar(av, av->qtd + 1);
    av->elementos[av->qtd++] = sv_inc(sv);
}

SV* av_get(AV* av, int indice) {
    if (indice < 0 || indice >= av->qtd) {
        erro_local(ctx_linha, ctx_coluna, "índice fora do array");
        exit(EXIT_FAILURE);
    }
    return sv_inc(av->elementos[indice]);
}

void av_libera(AV* av) {
    for (int i = 0; i < av->qtd; i++) sv_dec(av->elementos[i]);
    free(av->elementos);
    free(av);
}

HV* hv_new() {
    HV* hv = malloc(sizeof(HV));
    hv->itens = NULL;
    hv->qtd = 0;
    hv->cap_itens = 0;
    hv->baldes = NULL;
    hv->cap_baldes = 0;
    return hv;
}

static unsigned long hash_chave(const char* chave) {
    unsigned long h = 1469598103934665603UL;
    for (const unsigned char* p = (const unsigned char*)chave; *p != '\0'; p++) {
        h ^= (unsigned long)(*p);
        h *= 1099511628211UL;
    }
    return h;
}

static void hv_rehash(HV* hv, int nova_cap) {
    int* novos = malloc(nova_cap * sizeof(int));
    for (int i = 0; i < nova_cap; i++) novos[i] = -1;
    int mascara = nova_cap - 1;
    for (int i = 0; i < hv->qtd; i++) {
        int idx = (int)(hash_chave(hv->itens[i].chave) & (unsigned long)mascara);
        while (novos[idx] != -1) idx = (idx + 1) & mascara;
        novos[idx] = i;
    }
    free(hv->baldes);
    hv->baldes = novos;
    hv->cap_baldes = nova_cap;
}

static int hv_procurar(HV* hv, const char* chave) {
    if (!hv->baldes || hv->cap_baldes == 0) return -1;
    int mascara = hv->cap_baldes - 1;
    int idx = (int)(hash_chave(chave) & (unsigned long)mascara);
    while (hv->baldes[idx] != -1) {
        int item = hv->baldes[idx];
        if (strcmp(hv->itens[item].chave, chave) == 0) return item;
        idx = (idx + 1) & mascara;
    }
    return -1;
}

void hv_store(HV* hv, char* chave, SV* valor) {
    int existente = hv_procurar(hv, chave);
    if (existente >= 0) {
        sv_dec(hv->itens[existente].valor);
        hv->itens[existente].valor = sv_inc(valor);
        return;
    }

    if (hv->cap_baldes == 0) {
        hv_rehash(hv, 16);
    } else if ((hv->qtd + 1) * 10 > hv->cap_baldes * 7) {
        hv_rehash(hv, hv->cap_baldes * 2);
    }

    if (hv->qtd >= hv->cap_itens) {
        hv->cap_itens = hv->cap_itens ? hv->cap_itens * 2 : 8;
        hv->itens = realloc(hv->itens, hv->cap_itens * sizeof(HashItem));
    }

    int novo = hv->qtd;
    hv->itens[novo].chave = strdup(chave);
    hv->itens[novo].valor = sv_inc(valor);
    hv->qtd++;

    int mascara = hv->cap_baldes - 1;
    int idx = (int)(hash_chave(chave) & (unsigned long)mascara);
    while (hv->baldes[idx] != -1) idx = (idx + 1) & mascara;
    hv->baldes[idx] = novo;
}

SV* hv_fetch(HV* hv, char* chave) {
    int item = hv_procurar(hv, chave);
    if (item >= 0) return sv_inc(hv->itens[item].valor);
    erro_local(ctx_linha, ctx_coluna, "chave '%s' não encontrada no hash", chave);
    exit(EXIT_FAILURE);
}

void hv_libera(HV* hv) {
    for (int i = 0; i < hv->qtd; i++) {
        free(hv->itens[i].chave);
        sv_dec(hv->itens[i].valor);
    }
    free(hv->baldes);
    free(hv->itens);
    free(hv);
}

// ==========================================
// LEXER
// ==========================================

typedef enum {
    TOK_EOF,
    TOK_NUM,
    TOK_VAR,
    TOK_STRING,
    TOK_STRING_LIT,
    TOK_REGEX,
    TOK_MY,
    TOK_STATE,
    TOK_UNDEF,
    TOK_SUB,
    TOK_RETURN,
    TOK_IF,
    TOK_UNLESS,
    TOK_ELSE,
    TOK_WHILE,
    TOK_PRINT,
    TOK_SAY,
    TOK_SEMICOLON,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_ASSIGN,
    TOK_PLUS,
    TOK_MINUS,
    TOK_INC,
    TOK_DEC,
    TOK_MULT,
    TOK_DIV,
    TOK_DEFOR,
    TOK_MOD,
    TOK_DOT,
    TOK_COMMA,
    TOK_EQ,
    TOK_NEQ,
    TOK_NOT,
    TOK_LT,
    TOK_GT,
    TOK_LE,
    TOK_GE,
    TOK_MATCH,
    TOK_GREP,
    TOK_MAP,
    TOK_AND,
    TOK_OR,
    TOK_QUEST,
    TOK_COLON,
    TOK_EQSTR,
    TOK_NEQSTR,
    TOK_LTSTR,
    TOK_LESTR,
    TOK_GTSTR,
    TOK_GESTR,
    TOK_DEFINED,
    TOK_FOR,
    TOK_FOREACH,
    TOK_RANGE,
    TOK_FATCOMMA,
    TOK_KEYS,
    TOK_VALUES,
    TOK_SORT,
    TOK_LAST,
    TOK_NEXT,
    TOK_LENGTH,
    TOK_EXISTS,
    TOK_CHOMP,
    TOK_LC,
    TOK_UC,
    TOK_NOTMATCH,
    TOK_SUBST,
    TOK_EXIT,
    TOK_SPLIT,
    TOK_JOIN,
    TOK_SUBSTR,
    TOK_INDEX,
    TOK_RINDEX,
    TOK_PUSH,
    TOK_POP,
    TOK_SHIFT,
    TOK_UNSHIFT,
    TOK_REVERSE,
    TOK_CMP,
    TOK_SPACESHIP,
    TOK_AND_WORD,
    TOK_OR_WORD
} TokenType;

static const char* nome_token(TokenType tipo) {
    switch (tipo) {
        case TOK_EOF: return "fim de arquivo";
        case TOK_NUM: return "número";
        case TOK_VAR: return "variável";
        case TOK_STRING: return "string";
        case TOK_STRING_LIT: return "string literal";
        case TOK_REGEX: return "regex";
        case TOK_MY: return "my";
        case TOK_STATE: return "state";
        case TOK_UNDEF: return "undef";
        case TOK_SUB: return "sub";
        case TOK_RETURN: return "return";
        case TOK_IF: return "if";
        case TOK_UNLESS: return "unless";
        case TOK_ELSE: return "else";
        case TOK_WHILE: return "while";
        case TOK_PRINT: return "print";
        case TOK_SAY: return "say";
        case TOK_SEMICOLON: return ";";
        case TOK_LBRACE: return "{";
        case TOK_RBRACE: return "}";
        case TOK_LPAREN: return "(";
        case TOK_RPAREN: return ")";
        case TOK_LBRACKET: return "[";
        case TOK_RBRACKET: return "]";
        case TOK_ASSIGN: return "=";
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_INC: return "++";
        case TOK_DEC: return "--";
        case TOK_MULT: return "*";
        case TOK_DIV: return "/";
        case TOK_DEFOR: return "//";
        case TOK_MOD: return "%";
        case TOK_DOT: return ".";
        case TOK_COMMA: return ",";
        case TOK_EQ: return "==";
        case TOK_NEQ: return "!=";
        case TOK_NOT: return "!";
        case TOK_LT: return "<";
        case TOK_GT: return ">";
        case TOK_LE: return "<=";
        case TOK_GE: return ">=";
        case TOK_MATCH: return "=~";
        case TOK_GREP: return "grep";
        case TOK_MAP: return "map";
        case TOK_AND: return "&&";
        case TOK_OR: return "||";
        case TOK_QUEST: return "?";
        case TOK_COLON: return ":";
        case TOK_EQSTR: return "eq";
        case TOK_NEQSTR: return "ne";
        case TOK_LTSTR: return "lt";
        case TOK_LESTR: return "le";
        case TOK_GTSTR: return "gt";
        case TOK_GESTR: return "ge";
        case TOK_DEFINED: return "defined";
        case TOK_FOR: return "for";
        case TOK_FOREACH: return "foreach";
        case TOK_RANGE: return "..";
        case TOK_FATCOMMA: return "=>";
        case TOK_KEYS: return "keys";
        case TOK_VALUES: return "values";
        case TOK_SORT: return "sort";
        case TOK_LAST: return "last";
        case TOK_NEXT: return "next";
        case TOK_LENGTH: return "length";
        case TOK_EXISTS: return "exists";
        case TOK_CHOMP: return "chomp";
        case TOK_LC: return "lc";
        case TOK_UC: return "uc";
        case TOK_NOTMATCH: return "!~";
        case TOK_SUBST: return "s///";
        case TOK_EXIT: return "exit";
        case TOK_SPLIT: return "split";
        case TOK_JOIN: return "join";
        case TOK_SUBSTR: return "substr";
        case TOK_INDEX: return "index";
        case TOK_RINDEX: return "rindex";
        case TOK_PUSH: return "push";
        case TOK_POP: return "pop";
        case TOK_SHIFT: return "shift";
        case TOK_UNSHIFT: return "unshift";
        case TOK_REVERSE: return "reverse";
        case TOK_CMP: return "cmp";
        case TOK_SPACESHIP: return "<=>";
        case TOK_AND_WORD: return "and";
        case TOK_OR_WORD: return "or";
    }
    return "token desconhecido";
}

typedef struct {
    TokenType tipo;
    char* valor;
    int linha;
    int coluna;
} Token;

static char* codigo_fonte;
static int posicao;
static int token_inicio;
static int token_anterior_linha = 1;
static int token_anterior_coluna = 1;
typedef struct {
    char* dados;
    size_t len;
    size_t cap;
} BufferLex;

static BufferLex buffer_lex;

static void buffer_limpar(void) {
    buffer_lex.len = 0;
    if (buffer_lex.dados) buffer_lex.dados[0] = '\0';
}

static void buffer_anexar(char c) {
    if (buffer_lex.len + 2 > buffer_lex.cap) {
        buffer_lex.cap = buffer_lex.cap ? buffer_lex.cap * 2 : 256;
        buffer_lex.dados = realloc(buffer_lex.dados, buffer_lex.cap);
    }
    buffer_lex.dados[buffer_lex.len++] = c;
    buffer_lex.dados[buffer_lex.len] = '\0';
}

static const char* buffer_texto(void) {
    return buffer_lex.dados ? buffer_lex.dados : "";
}

static Token token_atual;

static int cache_posicao = 0;
static int cache_linha = 1;
static int cache_coluna = 1;

static void posicao_para_linha_coluna(int pos, int* linha, int* coluna) {
    int l;
    int c;
    int i;
    if (pos >= cache_posicao) {
        l = cache_linha;
        c = cache_coluna;
        i = cache_posicao;
    } else {
        l = 1;
        c = 1;
        i = 0;
    }
    for (; i < pos && codigo_fonte[i] != '\0'; i++) {
        if (codigo_fonte[i] == '\n') {
            l++;
            c = 1;
        } else {
            c++;
        }
    }
    cache_posicao = pos;
    cache_linha = l;
    cache_coluna = c;
    *linha = l;
    *coluna = c;
}

static void erro_local(int linha, int coluna, const char* formato, ...) {
    va_list args;
    fprintf(stderr, "Erro na linha %d, coluna %d: ", linha, coluna);
    va_start(args, formato);
    vfprintf(stderr, formato, args);
    va_end(args);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

static void aviso_local(int linha, int coluna, const char* formato, ...) {
    va_list args;
    fprintf(stderr, "Aviso na linha %d, coluna %d: ", linha, coluna);
    va_start(args, formato);
    vfprintf(stderr, formato, args);
    va_end(args);
    fputc('\n', stderr);
}

static char proximo_char() {
    return codigo_fonte[posicao++];
}

static void voltar_char(void) {
    posicao--;
}

static Token criar_token(TokenType tipo, const char* valor) {
    Token t;
    t.tipo = tipo;
    t.valor = valor ? strdup(valor) : NULL;
    posicao_para_linha_coluna(token_inicio, &t.linha, &t.coluna);
    return t;
}

static Token proximo_token();
static int esperando_operando = 1;

static int token_espera_operando(TokenType t) {
    switch (t) {
        case TOK_NUM:
        case TOK_STRING:
        case TOK_STRING_LIT:
        case TOK_VAR:
        case TOK_REGEX:
        case TOK_RPAREN:
        case TOK_RBRACE:
        case TOK_RBRACKET:
            return 0;
        default:
            return 1;
    }
}

static Token ler_palavra() {
    char c;
    buffer_limpar();
    while ((c = proximo_char()) != '\0' &&
           (isalnum((unsigned char)c) || c == '_'))
        buffer_anexar(c);
    voltar_char();
    const char* buffer = buffer_texto();

    if (strcmp(buffer, "my") == 0) return criar_token(TOK_MY, NULL);
    if (strcmp(buffer, "state") == 0) return criar_token(TOK_STATE, NULL);
    if (strcmp(buffer, "undef") == 0) return criar_token(TOK_UNDEF, NULL);
    if (strcmp(buffer, "sub") == 0) return criar_token(TOK_SUB, NULL);
    if (strcmp(buffer, "return") == 0) return criar_token(TOK_RETURN, NULL);
    if (strcmp(buffer, "if") == 0) return criar_token(TOK_IF, NULL);
    if (strcmp(buffer, "elsif") == 0) return criar_token(TOK_IF, NULL);
    if (strcmp(buffer, "unless") == 0) return criar_token(TOK_UNLESS, NULL);
    if (strcmp(buffer, "else") == 0) return criar_token(TOK_ELSE, NULL);
    if (strcmp(buffer, "while") == 0) return criar_token(TOK_WHILE, NULL);
    if (strcmp(buffer, "for") == 0) return criar_token(TOK_FOR, NULL);
    if (strcmp(buffer, "foreach") == 0) return criar_token(TOK_FOREACH, NULL);
    if (strcmp(buffer, "print") == 0) return criar_token(TOK_PRINT, NULL);
    if (strcmp(buffer, "say") == 0) return criar_token(TOK_SAY, NULL);
    if (strcmp(buffer, "grep") == 0) return criar_token(TOK_GREP, NULL);
    if (strcmp(buffer, "map") == 0) return criar_token(TOK_MAP, NULL);
    if (strcmp(buffer, "and") == 0) return criar_token(TOK_AND_WORD, NULL);
    if (strcmp(buffer, "or") == 0) return criar_token(TOK_OR_WORD, NULL);
    if (strcmp(buffer, "eq") == 0) return criar_token(TOK_EQSTR, NULL);
    if (strcmp(buffer, "ne") == 0) return criar_token(TOK_NEQSTR, NULL);
    if (strcmp(buffer, "lt") == 0) return criar_token(TOK_LTSTR, NULL);
    if (strcmp(buffer, "le") == 0) return criar_token(TOK_LESTR, NULL);
    if (strcmp(buffer, "gt") == 0) return criar_token(TOK_GTSTR, NULL);
    if (strcmp(buffer, "ge") == 0) return criar_token(TOK_GESTR, NULL);
    if (strcmp(buffer, "defined") == 0) return criar_token(TOK_DEFINED, NULL);
    if (strcmp(buffer, "keys") == 0) return criar_token(TOK_KEYS, NULL);
    if (strcmp(buffer, "values") == 0) return criar_token(TOK_VALUES, NULL);
    if (strcmp(buffer, "sort") == 0) return criar_token(TOK_SORT, NULL);
    if (strcmp(buffer, "last") == 0) return criar_token(TOK_LAST, NULL);
    if (strcmp(buffer, "next") == 0) return criar_token(TOK_NEXT, NULL);
    if (strcmp(buffer, "length") == 0) return criar_token(TOK_LENGTH, NULL);
    if (strcmp(buffer, "exists") == 0) return criar_token(TOK_EXISTS, NULL);
    if (strcmp(buffer, "chomp") == 0) return criar_token(TOK_CHOMP, NULL);
    if (strcmp(buffer, "lc") == 0) return criar_token(TOK_LC, NULL);
    if (strcmp(buffer, "uc") == 0) return criar_token(TOK_UC, NULL);
    if (strcmp(buffer, "exit") == 0) return criar_token(TOK_EXIT, NULL);
    if (strcmp(buffer, "split") == 0) return criar_token(TOK_SPLIT, NULL);
    if (strcmp(buffer, "join") == 0) return criar_token(TOK_JOIN, NULL);
    if (strcmp(buffer, "substr") == 0) return criar_token(TOK_SUBSTR, NULL);
    if (strcmp(buffer, "index") == 0) return criar_token(TOK_INDEX, NULL);
    if (strcmp(buffer, "rindex") == 0) return criar_token(TOK_RINDEX, NULL);
    if (strcmp(buffer, "push") == 0) return criar_token(TOK_PUSH, NULL);
    if (strcmp(buffer, "pop") == 0) return criar_token(TOK_POP, NULL);
    if (strcmp(buffer, "shift") == 0) return criar_token(TOK_SHIFT, NULL);
    if (strcmp(buffer, "unshift") == 0) return criar_token(TOK_UNSHIFT, NULL);
    if (strcmp(buffer, "reverse") == 0) return criar_token(TOK_REVERSE, NULL);
    if (strcmp(buffer, "cmp") == 0) return criar_token(TOK_CMP, NULL);

    return criar_token(TOK_VAR, buffer);
}

static Token ler_substituicao() {
    char delim = proximo_char();
    char c;
    buffer_limpar();

    while ((c = proximo_char()) != '\0' && c != delim) {
        if (c == '\\' && codigo_fonte[posicao] == delim) {
            buffer_anexar(proximo_char());
            continue;
        }
        buffer_anexar(c);
    }
    buffer_anexar('\x1f');

    while ((c = proximo_char()) != '\0' && c != delim) {
        if (c == '\\' && codigo_fonte[posicao] != '\0') {
            buffer_anexar(c);
            buffer_anexar(proximo_char());
            continue;
        }
        buffer_anexar(c);
    }
    buffer_anexar('\x1f');

    while (isalpha((unsigned char)codigo_fonte[posicao])) {
        buffer_anexar(proximo_char());
    }
    return criar_token(TOK_SUBST, buffer_texto());
}

static Token proximo_token() {
    char c;

    for (;;) {
        while ((c = proximo_char()) != '\0' && isspace((unsigned char)c));
        if (c == '#') {
            while ((c = proximo_char()) != '\0' && c != '\n');
            if (c == '\0') {
                voltar_char();
                token_inicio = posicao;
                c = proximo_char();
                return criar_token(TOK_EOF, NULL);
            }
            continue;
        }
        break;
    }
    voltar_char();
    token_inicio = posicao;
    c = proximo_char();
    if (c == '\0') return criar_token(TOK_EOF, NULL);

    if (c == 's' && codigo_fonte[posicao] == '/') {
        return ler_substituicao();
    }

    if (isalpha((unsigned char)c) || c == '_') {
        voltar_char();
        return ler_palavra();
    }

    if (c == '$' || c == '@' || (c == '%' && esperando_operando)) {
        buffer_limpar();
        buffer_anexar(c);
        if (c == '$' && codigo_fonte[posicao] == '#')
            buffer_anexar(proximo_char());
        while ((c = proximo_char()) != '\0' &&
               (isalnum((unsigned char)c) || c == '_'))
            buffer_anexar(c);
        voltar_char();
        return criar_token(TOK_VAR, buffer_texto());
    }

    if (isdigit((unsigned char)c) ||
        (c == '-' && isdigit((unsigned char)codigo_fonte[posicao]))) {
        buffer_limpar();
        buffer_anexar(c);
        while (isdigit((unsigned char)codigo_fonte[posicao]))
            buffer_anexar(proximo_char());
        if (codigo_fonte[posicao] == '.' &&
            isdigit((unsigned char)codigo_fonte[posicao + 1])) {
            buffer_anexar(proximo_char());
            while (isdigit((unsigned char)codigo_fonte[posicao]))
                buffer_anexar(proximo_char());
        }
        return criar_token(TOK_NUM, buffer_texto());
    }

    if (c == '\'') {
        buffer_limpar();
        while ((c = proximo_char()) != '\0' && c != '\'') {
            if (c == '\\' && codigo_fonte[posicao] != '\0' &&
                (codigo_fonte[posicao] == '\'' || codigo_fonte[posicao] == '\\')) {
                c = proximo_char();
            }
            buffer_anexar(c);
        }
        return criar_token(TOK_STRING_LIT, buffer_texto());
    }

    if (c == '"') {
        buffer_limpar();
        while ((c = proximo_char()) != '\0' && c != '"') {
            if (c == '\\' && codigo_fonte[posicao] != '\0') {
                char escapado = proximo_char();
                switch (escapado) {
                    case 'n': c = '\n'; break;
                    case 't': c = '\t'; break;
                    case '"': c = '"'; break;
                    case '\\': c = '\\'; break;
                    case '$': c = '\x01'; break;
                    default: c = escapado; break;
                }
            }
            buffer_anexar(c);
        }
        return criar_token(TOK_STRING, buffer_texto());
    }

    if (c == '/') {
        if (codigo_fonte[posicao] == '/') {
            proximo_char();
            return criar_token(TOK_DEFOR, NULL);
        }
        if (!esperando_operando) return criar_token(TOK_DIV, NULL);
        buffer_limpar();
        while ((c = proximo_char()) != '\0' && c != '/') {
            if (c == '\\' && codigo_fonte[posicao] != '\0') {
                buffer_anexar(c);
                c = proximo_char();
            }
            buffer_anexar(c);
        }
        return criar_token(TOK_REGEX, buffer_texto());
    }

    switch (c) {
        case ';': return criar_token(TOK_SEMICOLON, NULL);
        case '{': return criar_token(TOK_LBRACE, NULL);
        case '}': return criar_token(TOK_RBRACE, NULL);
        case '(': return criar_token(TOK_LPAREN, NULL);
        case ')': return criar_token(TOK_RPAREN, NULL);
        case '[': return criar_token(TOK_LBRACKET, NULL);
        case ']': return criar_token(TOK_RBRACKET, NULL);
        case ',': return criar_token(TOK_COMMA, NULL);
        case '.': {
            char d = proximo_char();
            if (d == '.') return criar_token(TOK_RANGE, NULL);
            voltar_char();
            return criar_token(TOK_DOT, NULL);
        }
        case '+':
            c = proximo_char();
            if (c == '+') return criar_token(TOK_INC, NULL);
            voltar_char();
            return criar_token(TOK_PLUS, NULL);
        case '-':
            c = proximo_char();
            if (c == '-') return criar_token(TOK_DEC, NULL);
            voltar_char();
            return criar_token(TOK_MINUS, NULL);
        case '*': return criar_token(TOK_MULT, NULL);
        case '%': return criar_token(TOK_MOD, NULL);
        case '=':
            c = proximo_char();
            if (c == '=') return criar_token(TOK_EQ, NULL);
            if (c == '~') return criar_token(TOK_MATCH, NULL);
            if (c == '>') return criar_token(TOK_FATCOMMA, NULL);
            voltar_char();
            return criar_token(TOK_ASSIGN, NULL);
        case '!':
            c = proximo_char();
            if (c == '=') return criar_token(TOK_NEQ, NULL);
            if (c == '~') return criar_token(TOK_NOTMATCH, NULL);
            voltar_char();
            return criar_token(TOK_NOT, NULL);
        case '<':
            c = proximo_char();
            if (c == '=') {
                char d = proximo_char();
                if (d == '>') return criar_token(TOK_SPACESHIP, NULL);
                voltar_char();
                return criar_token(TOK_LE, NULL);
            }
            voltar_char();
            return criar_token(TOK_LT, NULL);
        case '>':
            c = proximo_char();
            if (c == '=') return criar_token(TOK_GE, NULL);
            voltar_char();
            return criar_token(TOK_GT, NULL);
        case '&': {
            char d = proximo_char();
            if (d == '&') return criar_token(TOK_AND, NULL);
            break;
        }
        case '|': {
            char d = proximo_char();
            if (d == '|') return criar_token(TOK_OR, NULL);
            break;
        }
        case '?': return criar_token(TOK_QUEST, NULL);
        case ':': return criar_token(TOK_COLON, NULL);
    }

    int linha = 1;
    int coluna = 1;
    posicao_para_linha_coluna(token_inicio, &linha, &coluna);
    erro_local(linha, coluna, "caractere inesperado: '%c'", c);
}

static void avancar() {
    token_anterior_linha = token_atual.linha;
    token_anterior_coluna = token_atual.coluna;
    free(token_atual.valor);
    token_atual.valor = NULL;
    token_atual = proximo_token();
    esperando_operando = token_espera_operando(token_atual.tipo);
}

static void esperar(TokenType esperado) {
    if (token_atual.tipo != esperado) {
        erro_local(token_atual.linha, token_atual.coluna,
                   "erro de sintaxe: esperado '%s', encontrado '%s'",
                   nome_token(esperado), nome_token(token_atual.tipo));
    }
    avancar();
}

// ==========================================
// AST
// ==========================================

typedef enum {
    AST_NUM,
    AST_STR,
    AST_STRLIT,
    AST_VAR,
    AST_LISTA,
    AST_MY,
    AST_STATE,
    AST_ATRIBUICAO,
    AST_DEFOR,
    AST_INCREMENTO,
    AST_OP_LOGICO,
    AST_TERNARIO,
    AST_RANGE,
    AST_OP_BIN,
    AST_IF,
    AST_WHILE,
    AST_FOR,
    AST_FOREACH,
    AST_LAST,
    AST_NEXT,
    AST_PRINT,
    AST_SAY,
    AST_BLOCO,
    AST_SUB,
    AST_CHAMADA,
    AST_RETURN,
    AST_MATCH,
    AST_REGEX,
    AST_MATCH_OP,
    AST_SUBST,
    AST_GREP,
    AST_MAP,
    AST_INDEX,
    AST_HASH,
    AST_NOT,
    AST_DEFINED,
    AST_KEYS,
    AST_VALUES,
    AST_SORT,
    AST_LENGTH,
    AST_EXISTS,
    AST_CHOMP,
    AST_LC,
    AST_UC,
    AST_EXIT,
    AST_READLINE,
    AST_SPLIT,
    AST_JOIN,
    AST_SUBSTR,
    AST_INDEXOP,
    AST_PUSH,
    AST_POP,
    AST_SHIFT,
    AST_UNSHIFT,
    AST_REVERSE,
    AST_UNDEF
} TipoAST;

typedef struct NoAST NoAST;

struct NoAST {
    TipoAST tipo;
    int linha;
    int coluna;
    regex_t* re_cache;
    union {
        double numero;
        char* texto;
        char* variavel;
        struct { NoAST** elementos; int qtd; } lista;
        struct { char* nome; NoAST* alvo; NoAST* indice; NoAST* chave; NoAST* valor; } atribuicao;
        struct { char* nome; NoAST* valor; int id; } state;
        struct { NoAST* esq; NoAST* dir; } defor;
        struct { NoAST* alvo; TokenType op; int prefixo; } incremento;
        struct { NoAST* esq; NoAST* dir; TokenType op; } logico;
        struct { NoAST* cond; NoAST* sim; NoAST* nao; } ternario;
        struct { NoAST* esq; NoAST* dir; } range_op;
        struct { NoAST* esq; NoAST* dir; TokenType op; } op_bin;
        struct { NoAST* cond; NoAST* bloco; NoAST* senao; } if_stmt;
        struct { NoAST* cond; NoAST* bloco; } while_stmt;
        struct { NoAST* init; NoAST* cond; NoAST* passo; NoAST* bloco; } for_stmt;
        struct { char* variavel; NoAST* lista; NoAST* bloco; int lexical; } foreach_stmt;
        struct { NoAST* expr; } print_stmt;
        struct { NoAST** comandos; int qtd; } bloco;
        struct { char* nome; NoAST* bloco; } sub;
        struct { char* nome; NoAST** args; int qtd_args; } chamada;
        struct { NoAST* valor; } retorno;
        struct { NoAST* alvo; char* padrao; } match;
        struct { char* padrao; } regex_expr;
        struct { NoAST* alvo; NoAST* padrao; TokenType op; } match_op;
        struct { NoAST* alvo; char* padrao; char* substituicao; char* flags; } subst;
        struct { NoAST* padrao; NoAST* texto; NoAST* limite; } split;
        struct { NoAST* separador; NoAST* lista; } join;
        struct { NoAST* texto; NoAST* desloc; NoAST* tamanho; NoAST* substituicao; } substr;
        struct { NoAST* texto; NoAST* trecho; NoAST* posicao; int ultimo; } index_op;
        struct { NoAST* alvo; NoAST* valores; } lista_op;
        struct { NoAST* alvo; } alvo_op;
        struct { NoAST* bloco; NoAST* lista; } sort_stmt;
        struct { NoAST* bloco; NoAST* lista; } grep;
        struct { NoAST* bloco; NoAST* lista; } map;
        struct { NoAST* alvo; NoAST* indice; } index;
        struct { NoAST* alvo; NoAST* chave; } hash;
        struct { NoAST* expr; } unario;
        struct { int somente_stdin; } readline;
    } dados;
};

static NoAST* criar_no_num(double valor) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_NUM;
    no->dados.numero = valor;
    return no;
}

static NoAST* criar_no_str(char* texto) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_STR;
    no->dados.texto = strdup(texto);
    return no;
}

static NoAST* criar_no_str_literal(char* texto) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_STRLIT;
    no->dados.texto = strdup(texto);
    return no;
}

static NoAST* criar_no_var(char* nome) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_VAR;
    no->dados.variavel = strdup(nome);
    return no;
}

static NoAST* criar_no_lista(NoAST** elem, int qtd) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_LISTA;
    no->dados.lista.elementos = elem;
    no->dados.lista.qtd = qtd;
    return no;
}

static NoAST* criar_no_atribuicao(char* nome, NoAST* val) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_ATRIBUICAO;
    no->dados.atribuicao.nome = strdup(nome);
    no->dados.atribuicao.alvo = NULL;
    no->dados.atribuicao.indice = NULL;
    no->dados.atribuicao.chave = NULL;
    no->dados.atribuicao.valor = val;
    return no;
}

static NoAST* criar_no_atribuicao_indice(NoAST* alvo, NoAST* indice, NoAST* val) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_ATRIBUICAO;
    no->dados.atribuicao.nome = NULL;
    no->dados.atribuicao.alvo = alvo;
    no->dados.atribuicao.indice = indice;
    no->dados.atribuicao.chave = NULL;
    no->dados.atribuicao.valor = val;
    return no;
}

static NoAST* criar_no_atribuicao_hash(NoAST* alvo, NoAST* chave, NoAST* val) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_ATRIBUICAO;
    no->dados.atribuicao.nome = NULL;
    no->dados.atribuicao.alvo = alvo;
    no->dados.atribuicao.indice = NULL;
    no->dados.atribuicao.chave = chave;
    no->dados.atribuicao.valor = val;
    return no;
}

static NoAST* criar_no_defor(NoAST* esq, NoAST* dir) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_DEFOR;
    no->dados.defor.esq = esq;
    no->dados.defor.dir = dir;
    return no;
}

static NoAST* criar_no_incremento(NoAST* alvo, TokenType op, int prefixo) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_INCREMENTO;
    no->dados.incremento.alvo = alvo;
    no->dados.incremento.op = op;
    no->dados.incremento.prefixo = prefixo;
    return no;
}

static NoAST* criar_no_logico(NoAST* esq, TokenType op, NoAST* dir) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_OP_LOGICO;
    no->dados.logico.esq = esq;
    no->dados.logico.dir = dir;
    no->dados.logico.op = op;
    return no;
}

static NoAST* criar_no_ternario(NoAST* cond, NoAST* sim, NoAST* nao) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_TERNARIO;
    no->dados.ternario.cond = cond;
    no->dados.ternario.sim = sim;
    no->dados.ternario.nao = nao;
    return no;
}

static NoAST* criar_no_range(NoAST* esq, NoAST* dir) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_RANGE;
    no->dados.range_op.esq = esq;
    no->dados.range_op.dir = dir;
    return no;
}

static NoAST* criar_no_my(char* nome, NoAST* val) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_MY;
    no->dados.atribuicao.nome = strdup(nome);
    no->dados.atribuicao.alvo = NULL;
    no->dados.atribuicao.indice = NULL;
    no->dados.atribuicao.chave = NULL;
    no->dados.atribuicao.valor = val;
    return no;
}

static int proximo_id_estado = 1;

static NoAST* criar_no_state(char* nome, NoAST* val) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_STATE;
    no->dados.state.nome = strdup(nome);
    no->dados.state.valor = val;
    no->dados.state.id = proximo_id_estado++;
    return no;
}

static NoAST* criar_no_opbin(NoAST* e, TokenType op, NoAST* d) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_OP_BIN;
    no->dados.op_bin.esq = e;
    no->dados.op_bin.op = op;
    no->dados.op_bin.dir = d;
    return no;
}

static NoAST* criar_no_if(NoAST* cond, NoAST* bl, NoAST* be) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_IF;
    no->dados.if_stmt.cond = cond;
    no->dados.if_stmt.bloco = bl;
    no->dados.if_stmt.senao = be;
    return no;
}

static NoAST* criar_no_while(NoAST* cond, NoAST* bl) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_WHILE;
    no->dados.while_stmt.cond = cond;
    no->dados.while_stmt.bloco = bl;
    return no;
}

static NoAST* criar_no_for(NoAST* init, NoAST* cond, NoAST* passo, NoAST* bl) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_FOR;
    no->dados.for_stmt.init = init;
    no->dados.for_stmt.cond = cond;
    no->dados.for_stmt.passo = passo;
    no->dados.for_stmt.bloco = bl;
    return no;
}

static NoAST* criar_no_foreach(char* variavel, NoAST* lista, NoAST* bl, int lexical) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_FOREACH;
    no->dados.foreach_stmt.variavel = variavel ? strdup(variavel) : NULL;
    no->dados.foreach_stmt.lista = lista;
    no->dados.foreach_stmt.bloco = bl;
    no->dados.foreach_stmt.lexical = lexical;
    return no;
}

static NoAST* criar_no_controle_loop(TipoAST tipo) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = tipo;
    return no;
}

static NoAST* criar_no_print(NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_PRINT;
    no->dados.print_stmt.expr = expr;
    return no;
}

static NoAST* criar_no_say(NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_SAY;
    no->dados.print_stmt.expr = expr;
    return no;
}

static NoAST* criar_no_bloco(NoAST** cmds, int qtd) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_BLOCO;
    no->dados.bloco.comandos = cmds;
    no->dados.bloco.qtd = qtd;
    return no;
}

static NoAST* criar_no_sub(char* nome, NoAST* bloco) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_SUB;
    no->dados.sub.nome = strdup(nome);
    no->dados.sub.bloco = bloco;
    return no;
}

static NoAST* criar_no_chamada(char* nome, NoAST** args, int qtd) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_CHAMADA;
    no->dados.chamada.nome = strdup(nome);
    no->dados.chamada.args = args;
    no->dados.chamada.qtd_args = qtd;
    return no;
}

static NoAST* criar_no_return(NoAST* val) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_RETURN;
    no->dados.retorno.valor = val;
    return no;
}

static NoAST* criar_no_match(NoAST* alvo, char* padrao) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_MATCH;
    no->dados.match.alvo = alvo;
    no->dados.match.padrao = strdup(padrao);
    return no;
}

static NoAST* criar_no_regex(char* padrao) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_REGEX;
    no->dados.regex_expr.padrao = strdup(padrao);
    return no;
}

static NoAST* criar_no_match_op(NoAST* alvo, NoAST* padrao, TokenType op) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_MATCH_OP;
    no->dados.match_op.alvo = alvo;
    no->dados.match_op.padrao = padrao;
    no->dados.match_op.op = op;
    return no;
}

static NoAST* criar_no_subst(NoAST* alvo, char* padrao, char* substituicao, char* flags) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_SUBST;
    no->dados.subst.alvo = alvo;
    no->dados.subst.padrao = strdup(padrao ? padrao : "");
    no->dados.subst.substituicao = strdup(substituicao ? substituicao : "");
    no->dados.subst.flags = strdup(flags ? flags : "");
    return no;
}

static NoAST* criar_no_grep(NoAST* bloco, NoAST* lista) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_GREP;
    no->dados.grep.bloco = bloco;
    no->dados.grep.lista = lista;
    return no;
}

static NoAST* criar_no_map(NoAST* bloco, NoAST* lista) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_MAP;
    no->dados.map.bloco = bloco;
    no->dados.map.lista = lista;
    return no;
}

static NoAST* criar_no_index(NoAST* alvo, NoAST* indice) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_INDEX;
    no->dados.index.alvo = alvo;
    no->dados.index.indice = indice;
    return no;
}

static NoAST* criar_no_hash(NoAST* alvo, NoAST* chave) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_HASH;
    no->dados.hash.alvo = alvo;
    no->dados.hash.chave = chave;
    return no;
}

static NoAST* criar_no_not(NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_NOT;
    no->dados.unario.expr = expr;
    return no;
}

static NoAST* criar_no_defined(NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_DEFINED;
    no->dados.unario.expr = expr;
    return no;
}

static NoAST* criar_no_keys(NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_KEYS;
    no->dados.unario.expr = expr;
    return no;
}

static NoAST* criar_no_values(NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_VALUES;
    no->dados.unario.expr = expr;
    return no;
}

static NoAST* criar_no_sort(NoAST* bloco, NoAST* lista) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_SORT;
    no->dados.sort_stmt.bloco = bloco;
    no->dados.sort_stmt.lista = lista;
    return no;
}

static NoAST* criar_no_builtin_unario(TipoAST tipo, NoAST* expr) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = tipo;
    no->dados.unario.expr = expr;
    return no;
}

static NoAST* criar_no_readline(int somente_stdin) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_READLINE;
    no->dados.readline.somente_stdin = somente_stdin;
    return no;
}

static NoAST* criar_no_split(NoAST* padrao, NoAST* texto, NoAST* limite) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_SPLIT;
    no->dados.split.padrao = padrao;
    no->dados.split.texto = texto;
    no->dados.split.limite = limite;
    return no;
}

static NoAST* criar_no_join(NoAST* separador, NoAST* lista) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_JOIN;
    no->dados.join.separador = separador;
    no->dados.join.lista = lista;
    return no;
}

static NoAST* criar_no_substr(NoAST* texto, NoAST* desloc, NoAST* tamanho,
                              NoAST* substituicao) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_SUBSTR;
    no->dados.substr.texto = texto;
    no->dados.substr.desloc = desloc;
    no->dados.substr.tamanho = tamanho;
    no->dados.substr.substituicao = substituicao;
    return no;
}

static NoAST* criar_no_index_op(NoAST* texto, NoAST* trecho, NoAST* posicao,
                                int ultimo) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_INDEXOP;
    no->dados.index_op.texto = texto;
    no->dados.index_op.trecho = trecho;
    no->dados.index_op.posicao = posicao;
    no->dados.index_op.ultimo = ultimo;
    return no;
}

static NoAST* criar_no_lista_op(TipoAST tipo, NoAST* alvo, NoAST* valores) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = tipo;
    no->dados.lista_op.alvo = alvo;
    no->dados.lista_op.valores = valores;
    return no;
}

static NoAST* criar_no_alvo_op(TipoAST tipo, NoAST* alvo) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = tipo;
    no->dados.alvo_op.alvo = alvo;
    return no;
}

static NoAST* criar_no_undef(void) {
    NoAST* no = malloc(sizeof(NoAST));
    no->linha = token_anterior_linha;
    no->coluna = token_anterior_coluna;
    no->re_cache = NULL;
    no->tipo = AST_UNDEF;
    return no;
}

static void liberar_regex_cache(NoAST* no) {
    if (no->re_cache) {
        regfree(no->re_cache);
        free(no->re_cache);
        no->re_cache = NULL;
    }
}

static void libera_no(NoAST* no, int manter_sub) {
    if (!no) return;

    switch (no->tipo) {
        case AST_NUM:
        case AST_UNDEF:
            break;
        case AST_STR:
        case AST_STRLIT:
            free(no->dados.texto);
            break;
        case AST_VAR:
            free(no->dados.variavel);
            break;
        case AST_LISTA:
            for (int i = 0; i < no->dados.lista.qtd; i++)
                libera_no(no->dados.lista.elementos[i], manter_sub);
            free(no->dados.lista.elementos);
            break;
        case AST_MY:
        case AST_ATRIBUICAO:
            free(no->dados.atribuicao.nome);
            libera_no(no->dados.atribuicao.alvo, manter_sub);
            libera_no(no->dados.atribuicao.indice, manter_sub);
            libera_no(no->dados.atribuicao.chave, manter_sub);
            libera_no(no->dados.atribuicao.valor, manter_sub);
            break;
        case AST_STATE:
            free(no->dados.state.nome);
            libera_no(no->dados.state.valor, manter_sub);
            break;
        case AST_DEFOR:
            libera_no(no->dados.defor.esq, manter_sub);
            libera_no(no->dados.defor.dir, manter_sub);
            break;
        case AST_INCREMENTO:
            libera_no(no->dados.incremento.alvo, manter_sub);
            break;
        case AST_OP_LOGICO:
            libera_no(no->dados.logico.esq, manter_sub);
            libera_no(no->dados.logico.dir, manter_sub);
            break;
        case AST_TERNARIO:
            libera_no(no->dados.ternario.cond, manter_sub);
            libera_no(no->dados.ternario.sim, manter_sub);
            libera_no(no->dados.ternario.nao, manter_sub);
            break;
        case AST_RANGE:
            libera_no(no->dados.range_op.esq, manter_sub);
            libera_no(no->dados.range_op.dir, manter_sub);
            break;
        case AST_OP_BIN:
            libera_no(no->dados.op_bin.esq, manter_sub);
            libera_no(no->dados.op_bin.dir, manter_sub);
            break;
        case AST_IF:
            libera_no(no->dados.if_stmt.cond, manter_sub);
            libera_no(no->dados.if_stmt.bloco, manter_sub);
            libera_no(no->dados.if_stmt.senao, manter_sub);
            break;
        case AST_WHILE:
            libera_no(no->dados.while_stmt.cond, manter_sub);
            libera_no(no->dados.while_stmt.bloco, manter_sub);
            break;
        case AST_FOR:
            libera_no(no->dados.for_stmt.init, manter_sub);
            libera_no(no->dados.for_stmt.cond, manter_sub);
            libera_no(no->dados.for_stmt.passo, manter_sub);
            libera_no(no->dados.for_stmt.bloco, manter_sub);
            break;
        case AST_FOREACH:
            free(no->dados.foreach_stmt.variavel);
            libera_no(no->dados.foreach_stmt.lista, manter_sub);
            libera_no(no->dados.foreach_stmt.bloco, manter_sub);
            break;
        case AST_LAST:
        case AST_NEXT:
            break;
        case AST_PRINT:
        case AST_SAY:
            libera_no(no->dados.print_stmt.expr, manter_sub);
            break;
        case AST_BLOCO:
            for (int i = 0; i < no->dados.bloco.qtd; i++)
                libera_no(no->dados.bloco.comandos[i], manter_sub);
            free(no->dados.bloco.comandos);
            break;
        case AST_SUB:
            free(no->dados.sub.nome);
            if (!manter_sub) libera_no(no->dados.sub.bloco, manter_sub);
            break;
        case AST_CHAMADA:
            free(no->dados.chamada.nome);
            for (int i = 0; i < no->dados.chamada.qtd_args; i++)
                libera_no(no->dados.chamada.args[i], manter_sub);
            free(no->dados.chamada.args);
            break;
        case AST_RETURN:
            libera_no(no->dados.retorno.valor, manter_sub);
            break;
        case AST_MATCH:
            liberar_regex_cache(no);
            libera_no(no->dados.match.alvo, manter_sub);
            free(no->dados.match.padrao);
            break;
        case AST_REGEX:
            liberar_regex_cache(no);
            free(no->dados.regex_expr.padrao);
            break;
        case AST_MATCH_OP:
            libera_no(no->dados.match_op.alvo, manter_sub);
            libera_no(no->dados.match_op.padrao, manter_sub);
            break;
        case AST_SUBST:
            liberar_regex_cache(no);
            libera_no(no->dados.subst.alvo, manter_sub);
            free(no->dados.subst.padrao);
            free(no->dados.subst.substituicao);
            free(no->dados.subst.flags);
            break;
        case AST_SPLIT:
            libera_no(no->dados.split.padrao, manter_sub);
            libera_no(no->dados.split.texto, manter_sub);
            libera_no(no->dados.split.limite, manter_sub);
            break;
        case AST_JOIN:
            libera_no(no->dados.join.separador, manter_sub);
            libera_no(no->dados.join.lista, manter_sub);
            break;
        case AST_SUBSTR:
            libera_no(no->dados.substr.texto, manter_sub);
            libera_no(no->dados.substr.desloc, manter_sub);
            libera_no(no->dados.substr.tamanho, manter_sub);
            libera_no(no->dados.substr.substituicao, manter_sub);
            break;
        case AST_INDEXOP:
            libera_no(no->dados.index_op.texto, manter_sub);
            libera_no(no->dados.index_op.trecho, manter_sub);
            libera_no(no->dados.index_op.posicao, manter_sub);
            break;
        case AST_PUSH:
        case AST_UNSHIFT:
            libera_no(no->dados.lista_op.alvo, manter_sub);
            libera_no(no->dados.lista_op.valores, manter_sub);
            break;
        case AST_POP:
        case AST_SHIFT:
            libera_no(no->dados.alvo_op.alvo, manter_sub);
            break;
        case AST_GREP:
            libera_no(no->dados.grep.bloco, manter_sub);
            libera_no(no->dados.grep.lista, manter_sub);
            break;
        case AST_MAP:
            libera_no(no->dados.map.bloco, manter_sub);
            libera_no(no->dados.map.lista, manter_sub);
            break;
        case AST_INDEX:
            libera_no(no->dados.index.alvo, manter_sub);
            libera_no(no->dados.index.indice, manter_sub);
            break;
        case AST_HASH:
            libera_no(no->dados.hash.alvo, manter_sub);
            libera_no(no->dados.hash.chave, manter_sub);
            break;
        case AST_NOT:
        case AST_DEFINED:
        case AST_KEYS:
        case AST_VALUES:
        case AST_LENGTH:
        case AST_EXISTS:
        case AST_CHOMP:
        case AST_LC:
        case AST_UC:
        case AST_EXIT:
        case AST_REVERSE:
            libera_no(no->dados.unario.expr, manter_sub);
            break;
        case AST_READLINE:
            break;
        case AST_SORT:
            libera_no(no->dados.sort_stmt.bloco, manter_sub);
            libera_no(no->dados.sort_stmt.lista, manter_sub);
            break;
    }

    free(no);
}

// ==========================================
// PARSER
// ==========================================

static NoAST* parse_expressao();
static NoAST* parse_bloco();

static NoAST* parse_fator();

static int token_pode_iniciar_fator(TokenType tipo) {
    switch (tipo) {
        case TOK_NUM:
        case TOK_STRING:
        case TOK_STRING_LIT:
        case TOK_VAR:
        case TOK_REGEX:
        case TOK_LPAREN:
        case TOK_NOT:
        case TOK_DEFINED:
        case TOK_KEYS:
        case TOK_VALUES:
        case TOK_SORT:
        case TOK_LENGTH:
        case TOK_EXISTS:
        case TOK_CHOMP:
        case TOK_LC:
        case TOK_UC:
        case TOK_EXIT:
        case TOK_LT:
        case TOK_SPLIT:
        case TOK_JOIN:
        case TOK_SUBSTR:
        case TOK_INDEX:
        case TOK_RINDEX:
        case TOK_PUSH:
        case TOK_POP:
        case TOK_SHIFT:
        case TOK_UNSHIFT:
        case TOK_REVERSE:
        case TOK_INC:
        case TOK_DEC:
        case TOK_UNDEF:
        case TOK_GREP:
        case TOK_MAP:
            return 1;
        default:
            return 0;
    }
}

static NoAST* parse_operando_builtin() {
    if (!token_pode_iniciar_fator(token_atual.tipo)) return criar_no_var("$_");
    return parse_fator();
}

static NoAST* parse_no_subst_token() {
    char* valor = token_atual.valor ? token_atual.valor : "";
    char* sep1 = strchr(valor, '\x1f');
    char* sep2 = sep1 ? strchr(sep1 + 1, '\x1f') : NULL;
    if (!sep1 || !sep2) {
        erro_local(token_atual.linha, token_atual.coluna,
                   "substituição inválida");
    }
    *sep1 = '\0';
    *sep2 = '\0';
    NoAST* no = criar_no_subst(NULL, valor, sep1 + 1, sep2 + 1);
    avancar();
    return no;
}

static int token_eh_separador_lista(void) {
    return token_atual.tipo == TOK_COMMA || token_atual.tipo == TOK_FATCOMMA;
}

static void esperar_separador_lista(void) {
    if (!token_eh_separador_lista()) {
        erro_local(token_atual.linha, token_atual.coluna,
                   "erro de sintaxe: esperado ',', encontrado '%s'",
                   nome_token(token_atual.tipo));
    }
    avancar();
}

static NoAST* parse_padrao_split() {
    if (token_atual.tipo == TOK_DEFOR) {
        avancar();
        return NULL;
    }
    if (token_atual.tipo == TOK_REGEX) {
        char* padrao = strdup(token_atual.valor ? token_atual.valor : "");
        avancar();
        NoAST* no = criar_no_regex(padrao);
        free(padrao);
        return no;
    }
    return parse_fator();
}

static NoAST* parse_valores_builtin() {
    NoAST** elems = NULL;
    int qtd = 0;
    elems = realloc(elems, (qtd + 1) * sizeof(NoAST*));
    elems[qtd++] = parse_fator();
    while (token_eh_separador_lista()) {
        avancar();
        elems = realloc(elems, (qtd + 1) * sizeof(NoAST*));
        elems[qtd++] = parse_fator();
    }
    return criar_no_lista(elems, qtd);
}

static NoAST* parse_primario() {
    NoAST* no = NULL;

    if (token_atual.tipo == TOK_UNDEF) {
        avancar();
        return criar_no_undef();
    }
    if (token_atual.tipo == TOK_NOT) {
        avancar();
        return criar_no_not(parse_fator());
    }
    if (token_atual.tipo == TOK_DEFINED) {
        avancar();
        return criar_no_defined(parse_fator());
    }
    if (token_atual.tipo == TOK_KEYS) {
        avancar();
        return criar_no_keys(parse_fator());
    }
    if (token_atual.tipo == TOK_VALUES) {
        avancar();
        return criar_no_values(parse_fator());
    }
    if (token_atual.tipo == TOK_SORT) {
        avancar();
        NoAST* bloco = NULL;
        if (token_atual.tipo == TOK_LBRACE) bloco = parse_bloco();
        NoAST* lista = parse_fator();
        return criar_no_sort(bloco, lista);
    }
    if (token_atual.tipo == TOK_LENGTH) {
        avancar();
        return criar_no_builtin_unario(AST_LENGTH, parse_operando_builtin());
    }
    if (token_atual.tipo == TOK_EXISTS) {
        avancar();
        return criar_no_builtin_unario(AST_EXISTS, parse_fator());
    }
    if (token_atual.tipo == TOK_CHOMP) {
        avancar();
        return criar_no_builtin_unario(AST_CHOMP, parse_operando_builtin());
    }
    if (token_atual.tipo == TOK_LC) {
        avancar();
        return criar_no_builtin_unario(AST_LC, parse_operando_builtin());
    }
    if (token_atual.tipo == TOK_UC) {
        avancar();
        return criar_no_builtin_unario(AST_UC, parse_operando_builtin());
    }
    if (token_atual.tipo == TOK_EXIT) {
        avancar();
        NoAST* expr = token_pode_iniciar_fator(token_atual.tipo)
                          ? parse_fator()
                          : NULL;
        return criar_no_builtin_unario(AST_EXIT, expr);
    }
    if (token_atual.tipo == TOK_SPLIT) {
        avancar();
        int em_parenteses = token_atual.tipo == TOK_LPAREN;
        if (em_parenteses) avancar();
        NoAST* padrao = NULL;
        if (token_atual.tipo != TOK_SEMICOLON && token_atual.tipo != TOK_RPAREN)
            padrao = parse_padrao_split();
        else
            padrao = criar_no_str_literal(" ");
        NoAST* texto = NULL;
        NoAST* limite = NULL;
        if (token_eh_separador_lista()) {
            avancar();
            texto = parse_fator();
            if (token_eh_separador_lista()) {
                avancar();
                limite = parse_fator();
            }
        }
        if (em_parenteses) esperar(TOK_RPAREN);
        return criar_no_split(padrao, texto, limite);
    }
    if (token_atual.tipo == TOK_JOIN) {
        avancar();
        int em_parenteses = token_atual.tipo == TOK_LPAREN;
        if (em_parenteses) avancar();
        NoAST* separador = parse_fator();
        esperar_separador_lista();
        NoAST* lista = NULL;
        if (token_pode_iniciar_fator(token_atual.tipo)) lista = parse_fator();
        if (em_parenteses) esperar(TOK_RPAREN);
        return criar_no_join(separador, lista);
    }
    if (token_atual.tipo == TOK_SUBSTR) {
        avancar();
        int em_parenteses = token_atual.tipo == TOK_LPAREN;
        if (em_parenteses) avancar();
        NoAST* texto = parse_fator();
        esperar_separador_lista();
        NoAST* desloc = parse_fator();
        NoAST* tamanho = NULL;
        NoAST* substituicao = NULL;
        if (token_eh_separador_lista()) {
            avancar();
            tamanho = parse_fator();
            if (token_eh_separador_lista()) {
                avancar();
                substituicao = parse_fator();
            }
        }
        if (em_parenteses) esperar(TOK_RPAREN);
        return criar_no_substr(texto, desloc, tamanho, substituicao);
    }
    if (token_atual.tipo == TOK_INDEX || token_atual.tipo == TOK_RINDEX) {
        int ultimo = token_atual.tipo == TOK_RINDEX;
        avancar();
        int em_parenteses = token_atual.tipo == TOK_LPAREN;
        if (em_parenteses) avancar();
        NoAST* texto = parse_fator();
        esperar_separador_lista();
        NoAST* trecho = parse_fator();
        NoAST* posicao = NULL;
        if (token_eh_separador_lista()) {
            avancar();
            posicao = parse_fator();
        }
        if (em_parenteses) esperar(TOK_RPAREN);
        return criar_no_index_op(texto, trecho, posicao, ultimo);
    }
    if (token_atual.tipo == TOK_PUSH || token_atual.tipo == TOK_UNSHIFT) {
        TipoAST tipo = token_atual.tipo == TOK_PUSH ? AST_PUSH : AST_UNSHIFT;
        avancar();
        int em_parenteses = token_atual.tipo == TOK_LPAREN;
        if (em_parenteses) avancar();
        NoAST* alvo = NULL;
        if (token_pode_iniciar_fator(token_atual.tipo)) alvo = parse_fator();
        esperar_separador_lista();
        NoAST* valores = parse_valores_builtin();
        if (em_parenteses) esperar(TOK_RPAREN);
        return criar_no_lista_op(tipo, alvo, valores);
    }
    if (token_atual.tipo == TOK_POP || token_atual.tipo == TOK_SHIFT) {
        TipoAST tipo = token_atual.tipo == TOK_POP ? AST_POP : AST_SHIFT;
        avancar();
        int em_parenteses = token_atual.tipo == TOK_LPAREN;
        if (em_parenteses) avancar();
        NoAST* alvo = NULL;
        if (token_pode_iniciar_fator(token_atual.tipo)) alvo = parse_fator();
        if (em_parenteses) esperar(TOK_RPAREN);
        return criar_no_alvo_op(tipo, alvo);
    }
    if (token_atual.tipo == TOK_REVERSE) {
        avancar();
        return criar_no_builtin_unario(AST_REVERSE, parse_operando_builtin());
    }
    if (token_atual.tipo == TOK_LT) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        avancar();
        if (token_atual.tipo == TOK_GT) {
            avancar();
            NoAST* no = criar_no_readline(0);
            no->linha = linha_op;
            no->coluna = coluna_op;
            return no;
        }
        if (token_atual.tipo == TOK_VAR && token_atual.valor &&
            strcmp(token_atual.valor, "STDIN") == 0) {
            avancar();
            esperar(TOK_GT);
            NoAST* no = criar_no_readline(1);
            no->linha = linha_op;
            no->coluna = coluna_op;
            return no;
        }
        erro_local(token_atual.linha, token_atual.coluna,
                   "esperado <> ou <STDIN>");
    }
    if (token_atual.tipo == TOK_NUM) {
        no = criar_no_num(atof(token_atual.valor));
        avancar();
        return no;
    }
    if (token_atual.tipo == TOK_STRING) {
        no = criar_no_str(token_atual.valor);
        avancar();
        return no;
    }
    if (token_atual.tipo == TOK_STRING_LIT) {
        no = criar_no_str_literal(token_atual.valor);
        avancar();
        return no;
    }
    if (token_atual.tipo == TOK_REGEX) {
        char* padrao = strdup(token_atual.valor);
        avancar();
        esperar(TOK_MATCH);
        NoAST* alvo = parse_expressao();
        NoAST* resultado = criar_no_match(alvo, padrao);
        free(padrao);
        return resultado;
    }
    if (token_atual.tipo == TOK_SUBST) {
        return parse_no_subst_token();
    }
    if (token_atual.tipo == TOK_VAR) {
        char* nome = strdup(token_atual.valor);
        avancar();
        if (nome[0] != '$' && nome[0] != '@' && nome[0] != '%' &&
            token_atual.tipo == TOK_FATCOMMA) {
            NoAST* resultado = criar_no_str(nome);
            free(nome);
            return resultado;
        }
        if (token_atual.tipo == TOK_LPAREN) {
            avancar();
            NoAST** args = NULL;
            int qtd = 0;
            if (token_atual.tipo != TOK_RPAREN) {
                args = realloc(args, (qtd+1)*sizeof(NoAST*));
                args[qtd++] = parse_expressao();
                while (token_atual.tipo == TOK_COMMA || token_atual.tipo == TOK_FATCOMMA) {
                    avancar();
                    args = realloc(args, (qtd+1)*sizeof(NoAST*));
                    args[qtd++] = parse_expressao();
                }
            }
            esperar(TOK_RPAREN);
            NoAST* resultado = criar_no_chamada(nome, args, qtd);
            free(nome);
            return resultado;
        }
        if (token_atual.tipo == TOK_LBRACKET) {
            avancar();
            NoAST* indice = parse_expressao();
            esperar(TOK_RBRACKET);
            char* alvo = strdup(nome);
            if (alvo[0] == '$') alvo[0] = '@';
            NoAST* base = criar_no_var(alvo);
            free(alvo);
            free(nome);
            return criar_no_index(base, indice);
        }
        if (token_atual.tipo == TOK_LBRACE) {
            avancar();
            NoAST* chave = parse_expressao();
            esperar(TOK_RBRACE);
            char* alvo = strdup(nome);
            if (alvo[0] == '$') alvo[0] = '%';
            NoAST* base = criar_no_var(alvo);
            free(alvo);
            free(nome);
            return criar_no_hash(base, chave);
        }
        NoAST* resultado = criar_no_var(nome);
        free(nome);
        return resultado;
    }
    if (token_atual.tipo == TOK_LPAREN) {
        avancar();
        NoAST** elem = NULL;
        int qtd = 0;
        int tem_virgula = 0;
        if (token_atual.tipo != TOK_RPAREN) {
            elem = realloc(elem, (qtd+1)*sizeof(NoAST*));
            elem[qtd++] = parse_expressao();
            while (token_atual.tipo == TOK_COMMA || token_atual.tipo == TOK_FATCOMMA) {
                tem_virgula = 1;
                avancar();
                elem = realloc(elem, (qtd+1)*sizeof(NoAST*));
                elem[qtd++] = parse_expressao();
            }
        }
        esperar(TOK_RPAREN);
        if (qtd == 0 || tem_virgula)
            return criar_no_lista(elem, qtd);
        NoAST* unico = elem[0];
        free(elem);
        return unico;
    }
    if (token_atual.tipo == TOK_GREP) {
        avancar();
        NoAST* blk = parse_bloco();
        NoAST* lst = parse_expressao();
        return criar_no_grep(blk, lst);
    }
    if (token_atual.tipo == TOK_MAP) {
        avancar();
        NoAST* blk = parse_bloco();
        NoAST* lst = parse_expressao();
        return criar_no_map(blk, lst);
    }

    erro_local(token_atual.linha, token_atual.coluna,
               "fator inesperado: encontrado '%s'",
               nome_token(token_atual.tipo));
}

static int profundidade_parse = 0;

static NoAST* parse_fator_interno() {
    if (token_atual.tipo == TOK_INC || token_atual.tipo == TOK_DEC) {
        TokenType op = token_atual.tipo;
        avancar();
        return criar_no_incremento(parse_fator(), op, 1);
    }

    NoAST* no = parse_primario();
    while (token_atual.tipo == TOK_INC || token_atual.tipo == TOK_DEC) {
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_incremento(no, op, 0);
    }
    return no;
}

static NoAST* parse_fator() {
    if (++profundidade_parse > 512) {
        erro_local(token_atual.linha, token_atual.coluna,
                   "profundidade máxima de expressão excedida");
    }
    NoAST* no = parse_fator_interno();
    profundidade_parse--;
    return no;
}

static NoAST* parse_termo() {
    NoAST* no = parse_fator();
    while (token_atual.tipo == TOK_MULT || token_atual.tipo == TOK_DIV || token_atual.tipo == TOK_MOD) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_opbin(no, op, parse_fator());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_soma() {
    NoAST* no = parse_termo();
    while (token_atual.tipo == TOK_PLUS || token_atual.tipo == TOK_MINUS) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_opbin(no, op, parse_termo());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_concat() {
    NoAST* no = parse_soma();
    while (token_atual.tipo == TOK_DOT) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_opbin(no, op, parse_soma());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_match_rhs() {
    if (token_atual.tipo == TOK_REGEX) {
        char* padrao = strdup(token_atual.valor ? token_atual.valor : "");
        avancar();
        NoAST* no = criar_no_regex(padrao);
        free(padrao);
        return no;
    }
    if (token_atual.tipo == TOK_SUBST) {
        return parse_no_subst_token();
    }
    erro_local(token_atual.linha, token_atual.coluna,
               "esperado regex ou substituição após operador de match");
    return NULL;
}

static NoAST* parse_match() {
    NoAST* no = parse_concat();
    while (token_atual.tipo == TOK_MATCH || token_atual.tipo == TOK_NOTMATCH) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        NoAST* novo = criar_no_match_op(no, parse_match_rhs(), op);
        novo->linha = linha_op;
        novo->coluna = coluna_op;
        no = novo;
    }
    return no;
}

static NoAST* parse_comparacao() {
    NoAST* no = parse_match();
    while (token_atual.tipo == TOK_LT || token_atual.tipo == TOK_GT ||
           token_atual.tipo == TOK_LE || token_atual.tipo == TOK_GE ||
           token_atual.tipo == TOK_EQ || token_atual.tipo == TOK_NEQ ||
           token_atual.tipo == TOK_LTSTR || token_atual.tipo == TOK_GTSTR ||
           token_atual.tipo == TOK_LESTR || token_atual.tipo == TOK_GESTR ||
           token_atual.tipo == TOK_EQSTR || token_atual.tipo == TOK_NEQSTR ||
           token_atual.tipo == TOK_SPACESHIP || token_atual.tipo == TOK_CMP) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_opbin(no, op, parse_match());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_definido_ou() {
    NoAST* no = parse_comparacao();
    while (token_atual.tipo == TOK_DEFOR) {
        avancar();
        no = criar_no_defor(no, parse_comparacao());
    }
    return no;
}

static NoAST* parse_logico_and() {
    NoAST* no = parse_definido_ou();
    while (token_atual.tipo == TOK_AND) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_logico(no, op, parse_definido_ou());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_logico_or() {
    NoAST* no = parse_logico_and();
    while (token_atual.tipo == TOK_OR) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_logico(no, op, parse_logico_and());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_range() {
    NoAST* no = parse_logico_or();
    while (token_atual.tipo == TOK_RANGE) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        avancar();
        no = criar_no_range(no, parse_logico_or());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_ternario() {
    NoAST* cond = parse_range();
    if (token_atual.tipo != TOK_QUEST) return cond;

    int linha_op = token_atual.linha;
    int coluna_op = token_atual.coluna;
    avancar();
    NoAST* sim = parse_expressao();
    esperar(TOK_COLON);
    NoAST* nao = parse_ternario();
    NoAST* no = criar_no_ternario(cond, sim, nao);
    no->linha = linha_op;
    no->coluna = coluna_op;
    return no;
}

static NoAST* criar_no_atribuicao_de(NoAST* esq, NoAST* dir) {
    if (esq->tipo == AST_VAR) {
        NoAST* no = criar_no_atribuicao(esq->dados.variavel, dir);
        no->linha = esq->linha;
        no->coluna = esq->coluna;
        free(esq->dados.variavel);
        free(esq);
        return no;
    }
    if (esq->tipo == AST_INDEX) {
        NoAST* no = criar_no_atribuicao_indice(esq->dados.index.alvo,
                                                esq->dados.index.indice, dir);
        free(esq);
        return no;
    }
    if (esq->tipo == AST_HASH) {
        NoAST* no = criar_no_atribuicao_hash(esq->dados.hash.alvo,
                                              esq->dados.hash.chave, dir);
        free(esq);
        return no;
    }
    erro_local(token_atual.linha, token_atual.coluna,
               "alvo de atribuição inválido");
    return esq;
}

static NoAST* parse_atribuicao_ou_ternario() {
    NoAST* esq = parse_ternario();
    if (token_atual.tipo != TOK_ASSIGN) return esq;
    avancar();
    NoAST* dir = parse_ternario();
    return criar_no_atribuicao_de(esq, dir);
}

static NoAST* parse_logico_palavra_and() {
    NoAST* no = parse_atribuicao_ou_ternario();
    while (token_atual.tipo == TOK_AND_WORD) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_logico(no, op, parse_atribuicao_ou_ternario());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_logico_palavra() {
    NoAST* no = parse_logico_palavra_and();
    while (token_atual.tipo == TOK_OR_WORD) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        TokenType op = token_atual.tipo;
        avancar();
        no = criar_no_logico(no, op, parse_logico_palavra_and());
        no->linha = linha_op;
        no->coluna = coluna_op;
    }
    return no;
}

static NoAST* parse_expressao() {
    return parse_logico_palavra();
}

static NoAST* parse_comando();

static NoAST* parse_bloco() {
    if (++profundidade_parse > 512) {
        erro_local(token_atual.linha, token_atual.coluna,
                   "profundidade máxima de blocos excedida");
    }
    esperar(TOK_LBRACE);
    NoAST** cmds = NULL;
    int qtd = 0;
    while (token_atual.tipo != TOK_RBRACE && token_atual.tipo != TOK_EOF) {
        cmds = realloc(cmds, (qtd+1)*sizeof(NoAST*));
        cmds[qtd++] = parse_comando();
    }
    esperar(TOK_RBRACE);
    profundidade_parse--;
    return criar_no_bloco(cmds, qtd);
}

static NoAST* parse_for_parte() {
    if (token_atual.tipo == TOK_MY) {
        avancar();
        char* nome = strdup(token_atual.valor ? token_atual.valor : "");
        esperar(TOK_VAR);
        NoAST* val = NULL;
        if (token_atual.tipo == TOK_ASSIGN) {
            avancar();
            val = parse_expressao();
        }
        NoAST* no = criar_no_my(nome, val);
        free(nome);
        return no;
    }

    NoAST* esq = parse_expressao();
    if (token_atual.tipo != TOK_ASSIGN) return esq;

    avancar();
    NoAST* dir = parse_expressao();
    if (esq->tipo == AST_VAR) {
        NoAST* no = criar_no_atribuicao(esq->dados.variavel, dir);
        no->linha = esq->linha;
        no->coluna = esq->coluna;
        free(esq->dados.variavel);
        free(esq);
        return no;
    }
    if (esq->tipo == AST_INDEX) {
        NoAST* no = criar_no_atribuicao_indice(esq->dados.index.alvo,
                                                esq->dados.index.indice, dir);
        free(esq);
        return no;
    }
    if (esq->tipo == AST_HASH) {
        NoAST* no = criar_no_atribuicao_hash(esq->dados.hash.alvo,
                                              esq->dados.hash.chave, dir);
        free(esq);
        return no;
    }

    erro_local(token_atual.linha, token_atual.coluna,
               "alvo de atribuição inválido");
    return esq;
}

static NoAST* parse_foreach_restante() {
    char* variavel = NULL;
    int lexical = 0;
    if (token_atual.tipo == TOK_MY) {
        avancar();
        lexical = 1;
    }
    if (token_atual.tipo == TOK_VAR) {
        variavel = strdup(token_atual.valor ? token_atual.valor : "");
        esperar(TOK_VAR);
        if (variavel[0] != '$') {
            erro_local(token_atual.linha, token_atual.coluna,
                       "foreach espera uma variável escalar");
        }
    }
    esperar(TOK_LPAREN);
    NoAST* lista = NULL;
    if (token_atual.tipo == TOK_RPAREN) {
        lista = criar_no_lista(NULL, 0);
    } else {
        NoAST** elems = NULL;
        int qtd = 0;
        elems = realloc(elems, (qtd + 1) * sizeof(NoAST*));
        elems[qtd++] = parse_expressao();
        while (token_atual.tipo == TOK_COMMA || token_atual.tipo == TOK_FATCOMMA) {
            avancar();
            elems = realloc(elems, (qtd + 1) * sizeof(NoAST*));
            elems[qtd++] = parse_expressao();
        }
        if (qtd == 1) {
            lista = elems[0];
            free(elems);
        } else {
            lista = criar_no_lista(elems, qtd);
        }
    }
    esperar(TOK_RPAREN);
    NoAST* bloco = parse_bloco();
    NoAST* no = criar_no_foreach(variavel, lista, bloco, lexical);
    free(variavel);
    return no;
}

static int eh_modificador_postfix(void) {
    return token_atual.tipo == TOK_IF || token_atual.tipo == TOK_UNLESS ||
           token_atual.tipo == TOK_WHILE || token_atual.tipo == TOK_FOR;
}

static NoAST* bloco_unico(NoAST* stmt) {
    NoAST** cmds = malloc(sizeof(NoAST*));
    cmds[0] = stmt;
    return criar_no_bloco(cmds, 1);
}

static NoAST* aplicar_modificador_postfix(NoAST* stmt) {
    int linha_op = token_atual.linha;
    int coluna_op = token_atual.coluna;

    if (token_atual.tipo == TOK_IF) {
        avancar();
        NoAST* cond = parse_expressao();
        NoAST* no = criar_no_if(cond, bloco_unico(stmt), NULL);
        no->linha = linha_op;
        no->coluna = coluna_op;
        return no;
    }
    if (token_atual.tipo == TOK_UNLESS) {
        avancar();
        NoAST* cond = criar_no_not(parse_expressao());
        NoAST* no = criar_no_if(cond, bloco_unico(stmt), NULL);
        no->linha = linha_op;
        no->coluna = coluna_op;
        return no;
    }
    if (token_atual.tipo == TOK_WHILE) {
        avancar();
        NoAST* cond = parse_expressao();
        NoAST* no = criar_no_while(cond, bloco_unico(stmt));
        no->linha = linha_op;
        no->coluna = coluna_op;
        return no;
    }
    if (token_atual.tipo == TOK_FOR) {
        avancar();
        NoAST* lista = parse_expressao();
        NoAST* no = criar_no_foreach(NULL, lista, bloco_unico(stmt), 0);
        no->linha = linha_op;
        no->coluna = coluna_op;
        return no;
    }
    return stmt;
}

static NoAST* parse_comando() {
    NoAST* no = NULL;

    if (token_atual.tipo == TOK_MY) {
        avancar();
        char* nome = strdup(token_atual.valor ? token_atual.valor : "");
        esperar(TOK_VAR);
        NoAST* val = NULL;
        if (token_atual.tipo == TOK_ASSIGN) {
            avancar();
            val = parse_expressao();
        }
        esperar(TOK_SEMICOLON);
        no = criar_no_my(nome, val);
        free(nome);
        return no;
    }

    if (token_atual.tipo == TOK_STATE) {
        avancar();
        char* nome = strdup(token_atual.valor ? token_atual.valor : "");
        esperar(TOK_VAR);
        if (nome[0] != '$') {
            erro_local(token_atual.linha, token_atual.coluna,
                       "state suporta apenas escalares por enquanto");
        }
        NoAST* val;
        if (token_atual.tipo == TOK_ASSIGN) {
            avancar();
            val = parse_expressao();
        } else {
            val = criar_no_undef();
        }
        esperar(TOK_SEMICOLON);
        no = criar_no_state(nome, val);
        free(nome);
        return no;
    }

    if (token_atual.tipo == TOK_SUB) {
        avancar();
        char* nome = strdup(token_atual.valor ? token_atual.valor : "");
        esperar(TOK_VAR);
        NoAST* blk = parse_bloco();
        no = criar_no_sub(nome, blk);
        free(nome);
        return no;
    }

    if (token_atual.tipo == TOK_RETURN) {
        avancar();
        NoAST* val = parse_expressao();
        NoAST* stmt = criar_no_return(val);
        if (eh_modificador_postfix()) stmt = aplicar_modificador_postfix(stmt);
        esperar(TOK_SEMICOLON);
        return stmt;
    }

    if (token_atual.tipo == TOK_IF) {
        avancar();
        NoAST* cond = parse_expressao();
        NoAST* bloco = parse_bloco();
        NoAST* senao = NULL;
        if (token_atual.tipo == TOK_ELSE) {
            avancar();
            senao = (token_atual.tipo == TOK_IF) ? parse_comando() : parse_bloco();
        }
        return criar_no_if(cond, bloco, senao);
    }

    if (token_atual.tipo == TOK_UNLESS) {
        avancar();
        NoAST* cond = parse_expressao();
        NoAST* bloco = parse_bloco();
        NoAST* senao = NULL;
        if (token_atual.tipo == TOK_ELSE) {
            avancar();
            senao = (token_atual.tipo == TOK_IF) ? parse_comando() : parse_bloco();
        }
        return criar_no_if(criar_no_not(cond), bloco, senao);
    }

    if (token_atual.tipo == TOK_WHILE) {
        avancar();
        NoAST* cond = parse_expressao();
        NoAST* bloco = parse_bloco();
        return criar_no_while(cond, bloco);
    }

    if (token_atual.tipo == TOK_FOR) {
        avancar();
        if (token_atual.tipo != TOK_LPAREN) return parse_foreach_restante();
        esperar(TOK_LPAREN);
        NoAST* init = NULL;
        if (token_atual.tipo != TOK_SEMICOLON) init = parse_for_parte();
        esperar(TOK_SEMICOLON);
        NoAST* cond = NULL;
        if (token_atual.tipo != TOK_SEMICOLON) cond = parse_expressao();
        esperar(TOK_SEMICOLON);
        NoAST* passo = NULL;
        if (token_atual.tipo != TOK_RPAREN) passo = parse_for_parte();
        esperar(TOK_RPAREN);
        NoAST* bloco = parse_bloco();
        return criar_no_for(init, cond, passo, bloco);
    }

    if (token_atual.tipo == TOK_FOREACH) {
        avancar();
        return parse_foreach_restante();
    }

    if (token_atual.tipo == TOK_LBRACE) {
        return parse_bloco();
    }

    if (token_atual.tipo == TOK_LAST) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        avancar();
        NoAST* ctl = criar_no_controle_loop(AST_LAST);
        ctl->linha = linha_op;
        ctl->coluna = coluna_op;
        if (eh_modificador_postfix()) ctl = aplicar_modificador_postfix(ctl);
        esperar(TOK_SEMICOLON);
        return ctl;
    }

    if (token_atual.tipo == TOK_NEXT) {
        int linha_op = token_atual.linha;
        int coluna_op = token_atual.coluna;
        avancar();
        NoAST* ctl = criar_no_controle_loop(AST_NEXT);
        ctl->linha = linha_op;
        ctl->coluna = coluna_op;
        if (eh_modificador_postfix()) ctl = aplicar_modificador_postfix(ctl);
        esperar(TOK_SEMICOLON);
        return ctl;
    }

    if (token_atual.tipo == TOK_PRINT) {
        avancar();
        NoAST* expr = parse_expressao();
        NoAST* stmt = criar_no_print(expr);
        if (eh_modificador_postfix()) stmt = aplicar_modificador_postfix(stmt);
        esperar(TOK_SEMICOLON);
        return stmt;
    }

    if (token_atual.tipo == TOK_SAY) {
        avancar();
        NoAST* expr = parse_expressao();
        NoAST* stmt = criar_no_say(expr);
        if (eh_modificador_postfix()) stmt = aplicar_modificador_postfix(stmt);
        esperar(TOK_SEMICOLON);
        return stmt;
    }

    if (token_atual.tipo == TOK_SEMICOLON) {
        avancar();
        return criar_no_bloco(NULL, 0);
    }

    if (token_atual.tipo == TOK_VAR && token_atual.valor &&
        strcmp(token_atual.valor, "use") == 0) {
        avancar();
        int ignorado = token_atual.tipo == TOK_VAR && token_atual.valor &&
                       (strcmp(token_atual.valor, "strict") == 0 ||
                        strcmp(token_atual.valor, "warnings") == 0);
        if (!ignorado) {
            erro_local(token_atual.linha, token_atual.coluna,
                       "'use' suportado apenas para strict/warnings");
        }
        avancar();
        if (token_atual.tipo == TOK_SEMICOLON) avancar();
        return criar_no_bloco(NULL, 0);
    }

    NoAST* esq = parse_expressao();
    if (token_atual.tipo == TOK_ASSIGN) {
        avancar();
        NoAST* dir = parse_expressao();
        if (esq->tipo == AST_VAR) {
            no = criar_no_atribuicao(esq->dados.variavel, dir);
            no->linha = esq->linha;
            no->coluna = esq->coluna;
            free(esq->dados.variavel);
        } else if (esq->tipo == AST_INDEX)
            no = criar_no_atribuicao_indice(esq->dados.index.alvo,
                                            esq->dados.index.indice, dir);
        else if (esq->tipo == AST_HASH)
            no = criar_no_atribuicao_hash(esq->dados.hash.alvo,
                                          esq->dados.hash.chave, dir);
        else {
            erro_local(token_atual.linha, token_atual.coluna,
                       "alvo de atribuição inválido");
        }
        free(esq);
        if (eh_modificador_postfix()) no = aplicar_modificador_postfix(no);
        esperar(TOK_SEMICOLON);
        return no;
    }

    if (token_atual.tipo == TOK_RBRACE || token_atual.tipo == TOK_EOF)
        return esq;

    if (eh_modificador_postfix()) esq = aplicar_modificador_postfix(esq);
    esperar(TOK_SEMICOLON);
    return esq;
}

// ==========================================
// RUNTIME
// ==========================================

static SV* avaliar(NoAST* no);
static SV* executar(NoAST* no);
static SV* executar_atribuicao(NoAST* no);

static void marcar_ctx(NoAST* no) {
    if (!no) return;
    ctx_linha = no->linha;
    ctx_coluna = no->coluna;
}

typedef struct {
    char* nome;
    SV* valor;
    int id_estado;
} Variavel;

typedef struct {
    Variavel* vars;
    int qtd;
    int cap_vars;
    int* baldes;
    int cap_baldes;
} Escopo;

static Escopo* escopos = NULL;
static int qtd_escopos = 0;
static int cap_escopos = 0;

static void escopo_empilhar(void) {
    if (qtd_escopos == cap_escopos) {
        cap_escopos = cap_escopos ? cap_escopos * 2 : 8;
        escopos = realloc(escopos, cap_escopos * sizeof(Escopo));
    }
    escopos[qtd_escopos].vars = NULL;
    escopos[qtd_escopos].qtd = 0;
    escopos[qtd_escopos].cap_vars = 0;
    escopos[qtd_escopos].baldes = NULL;
    escopos[qtd_escopos].cap_baldes = 0;
    qtd_escopos++;
}

static void escopo_desempilhar(void) {
    if (qtd_escopos <= 0) return;
    Escopo* e = &escopos[--qtd_escopos];
    for (int i = 0; i < e->qtd; i++) {
        free(e->vars[i].nome);
        sv_dec(e->vars[i].valor);
    }
    free(e->baldes);
    free(e->vars);
    e->vars = NULL;
    e->qtd = 0;
    e->cap_vars = 0;
    e->baldes = NULL;
    e->cap_baldes = 0;
}

static void escopo_rehash(Escopo* e, int nova_cap) {
    int* novos = malloc(nova_cap * sizeof(int));
    for (int i = 0; i < nova_cap; i++) novos[i] = -1;
    int mascara = nova_cap - 1;
    for (int i = 0; i < e->qtd; i++) {
        int idx = (int)(hash_chave(e->vars[i].nome) & (unsigned long)mascara);
        while (novos[idx] != -1) idx = (idx + 1) & mascara;
        novos[idx] = i;
    }
    free(e->baldes);
    e->baldes = novos;
    e->cap_baldes = nova_cap;
}

static int escopo_procurar(Escopo* e, const char* nome) {
    if (!e->baldes || e->cap_baldes == 0) {
        for (int i = 0; i < e->qtd; i++) {
            if (strcmp(e->vars[i].nome, nome) == 0) return i;
        }
        return -1;
    }
    int mascara = e->cap_baldes - 1;
    int idx = (int)(hash_chave(nome) & (unsigned long)mascara);
    while (e->baldes[idx] != -1) {
        int item = e->baldes[idx];
        if (strcmp(e->vars[item].nome, nome) == 0) return item;
        idx = (idx + 1) & mascara;
    }
    return -1;
}

static void escopo_inserir_indice(Escopo* e, int indice) {
    if (e->cap_baldes == 0) {
        escopo_rehash(e, 16);
    } else if (e->qtd * 10 > e->cap_baldes * 7) {
        escopo_rehash(e, e->cap_baldes * 2);
    }
    int mascara = e->cap_baldes - 1;
    int idx = (int)(hash_chave(e->vars[indice].nome) & (unsigned long)mascara);
    while (e->baldes[idx] != -1) idx = (idx + 1) & mascara;
    e->baldes[idx] = indice;
}

typedef struct {
    int id;
    SV* valor;
} EstadoVar;

static EstadoVar* estados = NULL;
static int qtd_estados = 0;
static int cap_estados = 0;

static SV* estado_buscar(int id) {
    for (int i = 0; i < qtd_estados; i++) {
        if (estados[i].id == id) return sv_inc(estados[i].valor);
    }
    return NULL;
}

static void estado_registrar(int id, SV* valor) {
    if (qtd_estados == cap_estados) {
        cap_estados = cap_estados ? cap_estados * 2 : 8;
        estados = realloc(estados, cap_estados * sizeof(EstadoVar));
    }
    estados[qtd_estados].id = id;
    estados[qtd_estados].valor = sv_inc(valor);
    qtd_estados++;
}

static void estados_libera(void) {
    for (int i = 0; i < qtd_estados; i++) sv_dec(estados[i].valor);
    free(estados);
    estados = NULL;
    qtd_estados = 0;
    cap_estados = 0;
}

static void var_guardar_local_com_id(char* nome, SV* valor, int id_estado) {
    Escopo* e = &escopos[qtd_escopos - 1];
    int existente = escopo_procurar(e, nome);
    if (existente >= 0) {
        sv_dec(e->vars[existente].valor);
        e->vars[existente].valor = sv_inc(valor);
        e->vars[existente].id_estado = id_estado;
        return;
    }
    if (e->qtd >= e->cap_vars) {
        e->cap_vars = e->cap_vars ? e->cap_vars * 2 : 8;
        e->vars = realloc(e->vars, e->cap_vars * sizeof(Variavel));
    }
    e->vars[e->qtd].nome = strdup(nome);
    e->vars[e->qtd].valor = sv_inc(valor);
    e->vars[e->qtd].id_estado = id_estado;
    e->qtd++;
    escopo_inserir_indice(e, e->qtd - 1);
}

static void var_guardar_local(char* nome, SV* valor) {
    var_guardar_local_com_id(nome, valor, 0);
}

static SV* var_buscar(char* nome) {
    if (nome[0] == '$' && nome[1] == '#') {
        char* nome_array = malloc(strlen(nome) + 1);
        nome_array[0] = '@';
        strcpy(nome_array + 1, nome + 2);
        for (int i = qtd_escopos - 1; i >= 0; i--) {
            Escopo* e = &escopos[i];
            int j = escopo_procurar(e, nome_array);
            if (j >= 0) {
                SV* valor = e->vars[j].valor;
                int ultimo = (valor->flags & SV_AVOK) ? valor->u.av->qtd - 1 : -1;
                free(nome_array);
                return sv_new_iv(ultimo);
            }
        }
        free(nome_array);
    }
    for (int i = qtd_escopos - 1; i >= 0; i--) {
        Escopo* e = &escopos[i];
        int j = escopo_procurar(e, nome);
        if (j >= 0) return sv_inc(e->vars[j].valor);
    }
    erro_local(ctx_linha, ctx_coluna, "variável '%s' não declarada", nome);
    exit(EXIT_FAILURE);
}

static void anexar_bytes(char** saida, size_t* len, size_t* cap,
                         const char* trecho, size_t n) {
    while (*len + n + 1 > *cap) {
        *cap *= 2;
        *saida = realloc(*saida, *cap);
    }
    memcpy(*saida + *len, trecho, n);
    *len += n;
    (*saida)[*len] = '\0';
}

static SV* interpolar_string(const char* texto) {
    size_t cap = strlen(texto) + 1;
    size_t len = 0;
    char* saida = malloc(cap);
    saida[0] = '\0';

    const char* p = texto;
    while (*p) {
        if (*p == '\x01') {
            anexar_bytes(&saida, &len, &cap, "$", 1);
            p++;
            continue;
        }
        if (*p == '$' && p[1] >= '1' && p[1] <= '9') {
            char nome[3] = {'$', p[1], '\0'};
            SV* valor = var_buscar(nome);
            char* valor_txt = sv_str(valor);
            anexar_bytes(&saida, &len, &cap, valor_txt, strlen(valor_txt));
            free(valor_txt);
            sv_dec(valor);
            p += 2;
            continue;
        }
        if (*p == '$' && (isalpha((unsigned char)p[1]) || p[1] == '_')) {
            const char* inicio = p + 1;
            const char* fim = inicio;
            while (isalnum((unsigned char)*fim) || *fim == '_') fim++;
            size_t n = (size_t)(fim - inicio);
            char* nome = malloc(n + 2);
            nome[0] = '$';
            memcpy(nome + 1, inicio, n);
            nome[n + 1] = '\0';
            SV* valor = NULL;
            const char* depois = fim;
            if (*fim == '[') {
                const char* fecha = strchr(fim, ']');
                if (fecha) {
                    size_t ni = (size_t)(fecha - (fim + 1));
                    char* idx_txt = malloc(ni + 1);
                    memcpy(idx_txt, fim + 1, ni);
                    idx_txt[ni] = '\0';
                    long indice;
                    if (idx_txt[0] == '$') {
                        SV* iv_bruto = var_buscar(idx_txt);
                        SV* iv = sv_copiar(iv_bruto);
                        sv_2iv(iv);
                        indice = iv->u.iv;
                        sv_dec(iv);
                        sv_dec(iv_bruto);
                    } else {
                        indice = atol(idx_txt);
                    }
                    free(idx_txt);
                    char* nome_array = strdup(nome);
                    nome_array[0] = '@';
                    SV* arr = var_buscar(nome_array);
                    free(nome_array);
                    if (!(arr->flags & SV_AVOK) || indice < 0 || indice >= arr->u.av->qtd) {
                        erro_local(ctx_linha, ctx_coluna, "índice fora do array");
                    }
                    valor = sv_inc(arr->u.av->elementos[indice]);
                    sv_dec(arr);
                    depois = fecha + 1;
                }
            } else if (*fim == '{') {
                const char* fecha = strchr(fim, '}');
                if (fecha) {
                    size_t ni = (size_t)(fecha - (fim + 1));
                    char* chave_txt = malloc(ni + 1);
                    memcpy(chave_txt, fim + 1, ni);
                    chave_txt[ni] = '\0';
                    char* chave = NULL;
                    if (chave_txt[0] == '$') {
                        SV* kv = var_buscar(chave_txt);
                        chave = sv_str(kv);
                        sv_dec(kv);
                    } else if (ni >= 2 &&
                               ((chave_txt[0] == '"' && chave_txt[ni - 1] == '"') ||
                                (chave_txt[0] == '\'' && chave_txt[ni - 1] == '\''))) {
                        chave = malloc(ni - 1);
                        memcpy(chave, chave_txt + 1, ni - 2);
                        chave[ni - 2] = '\0';
                    } else {
                        chave = strdup(chave_txt);
                    }
                    free(chave_txt);
                    char* nome_hash = strdup(nome);
                    nome_hash[0] = '%';
                    SV* hv = var_buscar(nome_hash);
                    free(nome_hash);
                    if (!(hv->flags & SV_HVOK)) {
                        erro_local(ctx_linha, ctx_coluna, "alvo não é um hash");
                    }
                    valor = hv_fetch(hv->u.hv, chave);
                    sv_dec(hv);
                    free(chave);
                    depois = fecha + 1;
                }
            }
            if (!valor) valor = var_buscar(nome);
            char* valor_txt = sv_str(valor);
            anexar_bytes(&saida, &len, &cap, valor_txt, strlen(valor_txt));
            free(valor_txt);
            sv_dec(valor);
            free(nome);
            p = depois;
            continue;
        }
        anexar_bytes(&saida, &len, &cap, p, 1);
        p++;
    }

    SV* resultado = sv_new_pv(saida);
    free(saida);
    return resultado;
}

static void sv_set(SV* dest, SV* src) {
    if (!dest || !src || dest == src) return;

    if (dest->flags & SV_POK) free(dest->u.pv);
    if (dest->flags & SV_AVOK) av_libera(dest->u.av);
    if (dest->flags & SV_HVOK) hv_libera(dest->u.hv);

    dest->flags = SV_UNDEF;
    if (src->flags & SV_POK) {
        dest->flags = SV_POK;
        dest->u.pv = strdup(src->u.pv);
    } else if (src->flags & SV_NOK) {
        dest->flags = SV_NOK;
        dest->u.nv = src->u.nv;
    } else if (src->flags & SV_IOK) {
        dest->flags = SV_IOK;
        dest->u.iv = src->u.iv;
    } else if (src->flags & (SV_AVOK | SV_HVOK)) {
        dest->flags = SV_POK;
        dest->u.pv = sv_str(src);
    }
}

static SV* sv_copiar(SV* src) {
    if (!src) return sv_new_undef();
    if (src->flags & SV_AVOK) {
        AV* av = av_new();
        for (int i = 0; i < src->u.av->qtd; i++) {
            SV* item = sv_copiar(src->u.av->elementos[i]);
            av_push(av, item);
            sv_dec(item);
        }
        return sv_new_av(av);
    }
    if (src->flags & SV_HVOK) {
        HV* hv = hv_new();
        for (int i = 0; i < src->u.hv->qtd; i++) {
            SV* item = sv_copiar(src->u.hv->itens[i].valor);
            hv_store(hv, src->u.hv->itens[i].chave, item);
            sv_dec(item);
        }
        return sv_new_hv(hv);
    }
    SV* copia = sv_new_undef();
    sv_set(copia, src);
    return copia;
}

static void var_guardar(char* nome, SV* valor) {
    for (int i = qtd_escopos - 1; i >= 0; i--) {
        Escopo* e = &escopos[i];
        int j = escopo_procurar(e, nome);
        if (j >= 0) {
            if (nome[0] == '$' && nome[1] >= '1' && nome[1] <= '9' && nome[2] == '\0')
                capturas_estao_limpas = 0;
            if (e->vars[j].id_estado) {
                sv_set(e->vars[j].valor, valor);
            } else {
                sv_dec(e->vars[j].valor);
                e->vars[j].valor = sv_inc(valor);
            }
            return;
        }
    }
    erro_local(ctx_linha, ctx_coluna,
               "variável '%s' não declarada (declare com my/state)", nome);
}

typedef struct {
    char* nome;
    NoAST* bloco;
} SubRotina;

static SubRotina* subs = NULL;
static int qtd_subs = 0;

static void sub_registrar(char* nome, NoAST* bloco) {
    for (int i = 0; i < qtd_subs; i++) {
        if (subs[i].bloco == bloco) return;
    }
    subs = realloc(subs, (qtd_subs + 1) * sizeof(SubRotina));
    subs[qtd_subs].nome = strdup(nome);
    subs[qtd_subs].bloco = bloco;
    qtd_subs++;
}

typedef struct {
    jmp_buf jmp;
    SV* valor;
} RetornoCtx;

static RetornoCtx** pilha_retorno = NULL;
static int qtd_retorno = 0;
static int cap_retorno = 0;

static void fazer_return(NoAST* no) {
    if (qtd_retorno <= 0) {
        erro_local(ctx_linha, ctx_coluna, "return fora de subrotina");
        exit(EXIT_FAILURE);
    }
    RetornoCtx* ctx = pilha_retorno[qtd_retorno - 1];
    ctx->valor = avaliar(no->dados.retorno.valor);
    longjmp(ctx->jmp, 1);
}

#define ACAO_LOOP_NENHUMA 0
#define ACAO_LOOP_LAST 1
#define ACAO_LOOP_NEXT 2

typedef struct {
    jmp_buf jmp;
    volatile int acao;
} LoopCtx;

static LoopCtx** pilha_loop = NULL;
static int qtd_loop = 0;
static int cap_loop = 0;

static void loop_empilhar(LoopCtx* ctx) {
    if (qtd_loop == cap_loop) {
        cap_loop = cap_loop ? cap_loop * 2 : 8;
        pilha_loop = realloc(pilha_loop, cap_loop * sizeof(LoopCtx*));
    }
    pilha_loop[qtd_loop++] = ctx;
}

static void loop_desempilhar(void) {
    if (qtd_loop > 0) qtd_loop--;
}

static void fazer_controle_loop(NoAST* no, int acao) {
    (void)no;
    if (qtd_loop <= 0) {
        erro_local(ctx_linha, ctx_coluna,
                   acao == ACAO_LOOP_LAST ? "last fora de loop" : "next fora de loop");
    }
    LoopCtx* ctx = pilha_loop[qtd_loop - 1];
    ctx->acao = acao;
    longjmp(ctx->jmp, 1);
}

static int sv_truth(SV* sv) {
    if (!sv) return 0;
    if (sv->flags & SV_POK)
        return sv->u.pv[0] != '\0' && strcmp(sv->u.pv, "0") != 0;
    if (sv->flags & SV_IOK) return sv->u.iv != 0;
    if (sv->flags & SV_NOK) return sv->u.nv != 0.0;
    if (sv->flags & SV_AVOK) return sv->u.av->qtd > 0;
    if (sv->flags & SV_HVOK) return sv->u.hv->qtd > 0;
    return 0;
}

static int sv_defined(SV* sv) {
    return sv && !(sv->flags & SV_UNDEF);
}

static SV* avaliar_defor(NoAST* no) {
    SV* esq = avaliar(no->dados.defor.esq);
    if (sv_defined(esq)) return esq;
    sv_dec(esq);
    return avaliar(no->dados.defor.dir);
}

static SV* avaliar_range(NoAST* no) {
    int linha_op = ctx_linha;
    int coluna_op = ctx_coluna;
    SV* esq = avaliar(no->dados.range_op.esq);
    SV* dir = avaliar(no->dados.range_op.dir);

    ctx_linha = linha_op;
    ctx_coluna = coluna_op;
    ctx_operador = "..";
    SV* esq_num = sv_copiar(esq);
    SV* dir_num = sv_copiar(dir);
    sv_2nv(esq_num);
    sv_2nv(dir_num);

    AV* av = av_new();
    for (double v = esq_num->u.nv; v <= dir_num->u.nv + 1e-9; v += 1.0) {
        SV* item = sv_new_nv(v);
        av_push(av, item);
        sv_dec(item);
    }

    sv_dec(esq_num);
    sv_dec(dir_num);
    sv_dec(esq);
    sv_dec(dir);
    return sv_new_av(av);
}

static SV* avaliar_defined(NoAST* no) {
    SV* valor = avaliar(no->dados.unario.expr);
    int definido = sv_defined(valor);
    sv_dec(valor);
    return sv_new_iv(definido);
}

static SV* avaliar_length(NoAST* no) {
    SV* valor = avaliar(no->dados.unario.expr);
    if (valor->flags & SV_UNDEF) {
        aviso_local(ctx_linha, ctx_coluna, "valor undef usado em length");
        sv_dec(valor);
        return sv_new_iv(0);
    }
    char* texto = sv_str(valor);
    long n = (long)strlen(texto);
    free(texto);
    sv_dec(valor);
    return sv_new_iv(n);
}

static SV* avaliar_exists(NoAST* no) {
    NoAST* expr = no->dados.unario.expr;
    if (expr->tipo != AST_HASH) {
        erro_local(ctx_linha, ctx_coluna, "exists espera acesso a hash");
    }

    SV* alvo = avaliar(expr->dados.hash.alvo);
    SV* chave = avaliar(expr->dados.hash.chave);
    char* texto = sv_str(chave);
    int achou = 0;
    if (alvo->flags & SV_HVOK) {
        for (int i = 0; i < alvo->u.hv->qtd; i++) {
            if (strcmp(alvo->u.hv->itens[i].chave, texto) == 0) {
                achou = 1;
                break;
            }
        }
    }
    free(texto);
    sv_dec(chave);
    sv_dec(alvo);
    return sv_new_iv(achou);
}

static SV* avaliar_chomp(NoAST* no) {
    NoAST* expr = no->dados.unario.expr;
    if (expr->tipo == AST_VAR && expr->dados.variavel[0] != '$') {
        erro_local(ctx_linha, ctx_coluna, "chomp espera uma variável escalar");
    }
    if (expr->tipo != AST_VAR && expr->tipo != AST_INDEX && expr->tipo != AST_HASH) {
        erro_local(ctx_linha, ctx_coluna, "chomp espera uma variável");
    }

    SV* valor = avaliar(expr);
    if (valor->flags & SV_UNDEF) {
        sv_dec(valor);
        return sv_new_iv(0);
    }
    if (!(valor->flags & SV_POK)) sv_2pv(valor);

    size_t n = strlen(valor->u.pv);
    int removidos = 0;
    if (n > 0 && valor->u.pv[n - 1] == '\n') {
        valor->u.pv[n - 1] = '\0';
        removidos = 1;
    }
    sv_dec(valor);
    return sv_new_iv(removidos);
}

static SV* avaliar_lc_uc(NoAST* no, int maiusculo) {
    SV* valor = avaliar(no->dados.unario.expr);
    char* texto = sv_str(valor);
    for (size_t i = 0; texto[i] != '\0'; i++) {
        unsigned char c = (unsigned char)texto[i];
        if (maiusculo) {
            if (c >= 'a' && c <= 'z') texto[i] = (char)(c - 'a' + 'A');
        } else {
            if (c >= 'A' && c <= 'Z') texto[i] = (char)(c - 'A' + 'a');
        }
    }
    SV* resultado = sv_new_pv(texto);
    free(texto);
    sv_dec(valor);
    return resultado;
}

static SV* avaliar_keys_values(NoAST* no, int eh_values) {
    SV* alvo = avaliar(no->dados.unario.expr);
    if (!(alvo->flags & SV_HVOK)) {
        erro_local(ctx_linha, ctx_coluna,
                   eh_values ? "values espera um hash" : "keys espera um hash");
    }

    AV* av = av_new();
    for (int i = 0; i < alvo->u.hv->qtd; i++) {
        SV* item = eh_values ? sv_inc(alvo->u.hv->itens[i].valor)
                             : sv_new_pv(alvo->u.hv->itens[i].chave);
        av_push(av, item);
        sv_dec(item);
    }
    sv_dec(alvo);
    return sv_new_av(av);
}

static int comparar_sv_str(SV* a, SV* b) {
    char* ta = sv_str(a);
    char* tb = sv_str(b);
    int cmp = strcmp(ta, tb);
    free(ta);
    free(tb);
    return cmp;
}

static char** readline_argv = NULL;
static int readline_qtd = 0;
static int readline_idx = 0;
static FILE* readline_fh = NULL;

static FILE* entrada_buffer_fh = NULL;
static char entrada_buffer[8192];
static size_t entrada_len = 0;
static size_t entrada_pos = 0;

static char* ler_linha_dinamica(FILE* fh) {
    if (entrada_buffer_fh != fh) {
        entrada_buffer_fh = fh;
        entrada_len = 0;
        entrada_pos = 0;
    }

    size_t cap = 256;
    size_t len = 0;
    char* linha = malloc(cap);
    for (;;) {
        if (entrada_pos >= entrada_len) {
            entrada_len = fread(entrada_buffer, 1, sizeof(entrada_buffer), fh);
            entrada_pos = 0;
            if (entrada_len == 0) {
                if (len == 0) {
                    free(linha);
                    return NULL;
                }
                break;
            }
        }
        char* quebra = memchr(entrada_buffer + entrada_pos, '\n',
                               entrada_len - entrada_pos);
        size_t trecho = quebra ? (size_t)(quebra - (entrada_buffer + entrada_pos)) + 1
                               : entrada_len - entrada_pos;
        if (len + trecho + 1 > cap) {
            while (len + trecho + 1 > cap) cap *= 2;
            linha = realloc(linha, cap);
        }
        memcpy(linha + len, entrada_buffer + entrada_pos, trecho);
        len += trecho;
        entrada_pos += trecho;
        if (quebra) break;
    }
    linha[len] = '\0';
    return linha;
}

static SV* readline_retornar(char* linha) {
    SV* valor = linha ? sv_new_pv_dono(linha) : sv_new_undef();
    var_guardar("$_", valor);
    return valor;
}

static SV* ler_proxima_linha(int somente_stdin) {
    if (somente_stdin) {
        return readline_retornar(ler_linha_dinamica(stdin));
    }

    if (!readline_fh) {
        if (readline_idx >= readline_qtd) {
            if (readline_qtd == 0) return readline_retornar(ler_linha_dinamica(stdin));
            return readline_retornar(NULL);
        }
        const char* nome = readline_argv[readline_idx++];
        readline_fh = fopen(nome, "r");
        if (!readline_fh) {
            erro_local(ctx_linha, ctx_coluna,
                       "não foi possível abrir '%s'", nome);
        }
    }

    char* linha = ler_linha_dinamica(readline_fh);
    if (!linha) {
        fclose(readline_fh);
        readline_fh = NULL;
        return ler_proxima_linha(somente_stdin);
    }
    return readline_retornar(linha);
}

static SV* avaliar_readline(NoAST* no) {
    return ler_proxima_linha(no->dados.readline.somente_stdin);
}

static SV* executar_modo_filtro(NoAST* bloco, int imprimir) {
    LoopCtx ctx;
    ctx.acao = ACAO_LOOP_NENHUMA;
    loop_empilhar(&ctx);

    SV* volatile ultimo = NULL;
    for (;;) {
        SV* linha = ler_proxima_linha(0);
        int tem_linha = sv_defined(linha);
        sv_dec(linha);
        if (!tem_linha) break;

        ctx.acao = ACAO_LOOP_NENHUMA;
        if (setjmp(ctx.jmp) == 0) {
            if (ultimo) {
                sv_dec(ultimo);
                ultimo = NULL;
            }
            ultimo = executar(bloco);
        } else if (ctx.acao == ACAO_LOOP_LAST) {
            break;
        }

        if (imprimir && ctx.acao != ACAO_LOOP_NEXT) {
            SV* under = var_buscar("$_");
            char* texto = sv_str(under);
            fputs(texto, stdout);
            free(texto);
            sv_dec(under);
        }
    }

    loop_desempilhar();
    if (!ultimo) ultimo = sv_new_iv(0);
    return ultimo;
}

typedef struct {
    const char* nome;
    long inicio;
    long fim;
} SegmentoFiltro;

typedef struct {
    SegmentoFiltro* segs;
    int qtd_segs;
    char* temp;
    pid_t pid;
} TrabalhoFiltro;

static long tamanho_arquivo_filtro(const char* nome) {
    FILE* fh = fopen(nome, "r");
    if (!fh) {
        erro_local(ctx_linha, ctx_coluna, "não foi possível abrir '%s'", nome);
    }
    if (fseek(fh, 0, SEEK_END) != 0) {
        fclose(fh);
        return LONG_MAX;
    }
    long tamanho = ftell(fh);
    fclose(fh);
    return tamanho < 0 ? 0 : tamanho;
}

static int executar_trabalho_filtro(NoAST* bloco, int imprimir,
                                     SegmentoFiltro* segs, int qtd_segs,
                                     const char* saida) {
    FILE* out = saida ? fopen(saida, "w") : stdout;
    if (!out) {
        erro_local(ctx_linha, ctx_coluna, "não foi possível criar arquivo temporário");
    }

    LoopCtx ctx;
    ctx.acao = ACAO_LOOP_NENHUMA;
    loop_empilhar(&ctx);
    int parar = 0;

    for (int s = 0; s < qtd_segs && !parar; s++) {
        FILE* volatile in = fopen(segs[s].nome, "r");
        if (!in) {
            erro_local(ctx_linha, ctx_coluna,
                       "não foi possível abrir '%s'", segs[s].nome);
        }
        long posicao = 0;
        if (segs[s].inicio > 0) {
            if (fseek(in, segs[s].inicio - 1, SEEK_SET) != 0) {
                fclose(in);
                loop_desempilhar();
                if (saida) fclose(out); else fflush(out);
                return 1;
            }
            int c;
            while ((c = fgetc(in)) != EOF && c != '\n') {
            }
            posicao = ftell(in);
            if (posicao < 0) posicao = segs[s].inicio;
        }

        while (!parar && posicao < segs[s].fim) {
            char* linha = ler_linha_dinamica(in);
            if (!linha) break;
            long proxima = posicao + (long)strlen(linha);
            SV* linha_sv = readline_retornar(linha);
            sv_dec(linha_sv);

            ctx.acao = ACAO_LOOP_NENHUMA;
            if (setjmp(ctx.jmp) == 0) {
                SV* r = executar(bloco);
                sv_dec(r);
            } else if (ctx.acao == ACAO_LOOP_LAST) {
                parar = 1;
            }

            if (imprimir && ctx.acao != ACAO_LOOP_NEXT) {
                SV* under = var_buscar("$_");
                char* texto = sv_str(under);
                fputs(texto, out);
                free(texto);
                sv_dec(under);
            }
            posicao = proxima;
        }
        fclose(in);
    }

    loop_desempilhar();
    if (saida) fclose(out); else fflush(out);
    return 0;
}

static int nome_perigoso_para_paralelo(const char* nome) {
    if (!nome) return 0;
    if (nome[0] == '$' && nome[1] >= '1' && nome[1] <= '9' && nome[2] == '\0') return 1;
    if (strcmp(nome, "$a") == 0 || strcmp(nome, "$b") == 0) return 1;
    if (strcmp(nome, "@ARGV") == 0) return 1;
    return 0;
}

static int texto_tem_interpolacao_perigosa(const char* texto) {
    if (!texto) return 0;
    for (const char* p = texto; *p != '\0'; p++) {
        if (*p != '$') continue;
        if (p[1] >= '1' && p[1] <= '9') return 1;
        if ((p[1] == 'a' || p[1] == 'b') &&
            !(isalnum((unsigned char)p[2]) || p[2] == '_')) return 1;
        if (strncmp(p + 1, "ARGV", 4) == 0 &&
            !(isalnum((unsigned char)p[5]) || p[5] == '_')) return 1;
    }
    return 0;
}

static int contem_no_tipo(NoAST* no, TipoAST b1, TipoAST b2, TipoAST b3) {
    if (!no) return 0;
    if (no->tipo == b1 || no->tipo == b2 || no->tipo == b3) return 1;
    if (no->tipo == AST_STR && texto_tem_interpolacao_perigosa(no->dados.texto)) return 1;
    if (no->tipo == AST_VAR && nome_perigoso_para_paralelo(no->dados.variavel)) return 1;
    if ((no->tipo == AST_MY || no->tipo == AST_ATRIBUICAO) &&
        nome_perigoso_para_paralelo(no->dados.atribuicao.nome)) return 1;
    switch (no->tipo) {
        case AST_LISTA:
            for (int i = 0; i < no->dados.lista.qtd; i++)
                if (contem_no_tipo(no->dados.lista.elementos[i], b1, b2, b3)) return 1;
            return 0;
        case AST_MY:
        case AST_ATRIBUICAO:
            return contem_no_tipo(no->dados.atribuicao.alvo, b1, b2, b3) ||
                   contem_no_tipo(no->dados.atribuicao.indice, b1, b2, b3) ||
                   contem_no_tipo(no->dados.atribuicao.chave, b1, b2, b3) ||
                   contem_no_tipo(no->dados.atribuicao.valor, b1, b2, b3);
        case AST_DEFOR:
        case AST_RANGE:
            return contem_no_tipo(no->dados.defor.esq, b1, b2, b3) ||
                   contem_no_tipo(no->dados.defor.dir, b1, b2, b3);
        case AST_INCREMENTO:
            return contem_no_tipo(no->dados.incremento.alvo, b1, b2, b3);
        case AST_OP_LOGICO:
        case AST_OP_BIN:
            return contem_no_tipo(no->dados.logico.esq, b1, b2, b3) ||
                   contem_no_tipo(no->dados.logico.dir, b1, b2, b3);
        case AST_TERNARIO:
            return contem_no_tipo(no->dados.ternario.cond, b1, b2, b3) ||
                   contem_no_tipo(no->dados.ternario.sim, b1, b2, b3) ||
                   contem_no_tipo(no->dados.ternario.nao, b1, b2, b3);
        case AST_IF:
            return contem_no_tipo(no->dados.if_stmt.cond, b1, b2, b3) ||
                   contem_no_tipo(no->dados.if_stmt.bloco, b1, b2, b3) ||
                   contem_no_tipo(no->dados.if_stmt.senao, b1, b2, b3);
        case AST_WHILE:
            return contem_no_tipo(no->dados.while_stmt.cond, b1, b2, b3) ||
                   contem_no_tipo(no->dados.while_stmt.bloco, b1, b2, b3);
        case AST_FOR:
            return contem_no_tipo(no->dados.for_stmt.init, b1, b2, b3) ||
                   contem_no_tipo(no->dados.for_stmt.cond, b1, b2, b3) ||
                   contem_no_tipo(no->dados.for_stmt.passo, b1, b2, b3) ||
                   contem_no_tipo(no->dados.for_stmt.bloco, b1, b2, b3);
        case AST_FOREACH:
            return contem_no_tipo(no->dados.foreach_stmt.lista, b1, b2, b3) ||
                   contem_no_tipo(no->dados.foreach_stmt.bloco, b1, b2, b3);
        case AST_PRINT:
        case AST_SAY:
            return contem_no_tipo(no->dados.print_stmt.expr, b1, b2, b3);
        case AST_BLOCO:
            for (int i = 0; i < no->dados.bloco.qtd; i++)
                if (contem_no_tipo(no->dados.bloco.comandos[i], b1, b2, b3)) return 1;
            return 0;
        case AST_SUB:
            return contem_no_tipo(no->dados.sub.bloco, b1, b2, b3);
        case AST_CHAMADA:
            for (int i = 0; i < no->dados.chamada.qtd_args; i++)
                if (contem_no_tipo(no->dados.chamada.args[i], b1, b2, b3)) return 1;
            return 0;
        case AST_RETURN:
            return contem_no_tipo(no->dados.retorno.valor, b1, b2, b3);
        case AST_MATCH:
            return contem_no_tipo(no->dados.match.alvo, b1, b2, b3);
        case AST_MATCH_OP:
            return contem_no_tipo(no->dados.match_op.alvo, b1, b2, b3) ||
                   contem_no_tipo(no->dados.match_op.padrao, b1, b2, b3);
        case AST_SUBST:
            return contem_no_tipo(no->dados.subst.alvo, b1, b2, b3);
        case AST_SPLIT:
            return contem_no_tipo(no->dados.split.padrao, b1, b2, b3) ||
                   contem_no_tipo(no->dados.split.texto, b1, b2, b3) ||
                   contem_no_tipo(no->dados.split.limite, b1, b2, b3);
        case AST_JOIN:
            return contem_no_tipo(no->dados.join.separador, b1, b2, b3) ||
                   contem_no_tipo(no->dados.join.lista, b1, b2, b3);
        case AST_SUBSTR:
            return contem_no_tipo(no->dados.substr.texto, b1, b2, b3) ||
                   contem_no_tipo(no->dados.substr.desloc, b1, b2, b3) ||
                   contem_no_tipo(no->dados.substr.tamanho, b1, b2, b3) ||
                   contem_no_tipo(no->dados.substr.substituicao, b1, b2, b3);
        case AST_INDEXOP:
            return contem_no_tipo(no->dados.index_op.texto, b1, b2, b3) ||
                   contem_no_tipo(no->dados.index_op.trecho, b1, b2, b3) ||
                   contem_no_tipo(no->dados.index_op.posicao, b1, b2, b3);
        case AST_PUSH:
        case AST_UNSHIFT:
            return contem_no_tipo(no->dados.lista_op.alvo, b1, b2, b3) ||
                   contem_no_tipo(no->dados.lista_op.valores, b1, b2, b3);
        case AST_POP:
        case AST_SHIFT:
            return contem_no_tipo(no->dados.alvo_op.alvo, b1, b2, b3);
        case AST_GREP:
        case AST_MAP:
            return contem_no_tipo(no->dados.grep.bloco, b1, b2, b3) ||
                   contem_no_tipo(no->dados.grep.lista, b1, b2, b3);
        case AST_INDEX:
            return contem_no_tipo(no->dados.index.alvo, b1, b2, b3) ||
                   contem_no_tipo(no->dados.index.indice, b1, b2, b3);
        case AST_HASH:
            return contem_no_tipo(no->dados.hash.alvo, b1, b2, b3) ||
                   contem_no_tipo(no->dados.hash.chave, b1, b2, b3);
        case AST_NOT:
        case AST_DEFINED:
        case AST_KEYS:
        case AST_VALUES:
        case AST_LENGTH:
        case AST_EXISTS:
        case AST_CHOMP:
        case AST_LC:
        case AST_UC:
        case AST_EXIT:
        case AST_REVERSE:
            return contem_no_tipo(no->dados.unario.expr, b1, b2, b3);
        case AST_SORT:
            return contem_no_tipo(no->dados.sort_stmt.bloco, b1, b2, b3) ||
                   contem_no_tipo(no->dados.sort_stmt.lista, b1, b2, b3);
        default:
            return 0;
    }
}

static SV* executar_modo_filtro_paralelo(NoAST* bloco, int imprimir, int jobs) {
    if (jobs < 1) jobs = 1;
    if (jobs > 64) jobs = 64;
    int qtd_arquivos = readline_qtd;
    TrabalhoFiltro* trabalhos = NULL;
    int qtd_trabalhos = 0;
    int cap_trabalhos = 0;

    if (qtd_arquivos == 1) {
        const char* nome = readline_argv[0];
        long tamanho = tamanho_arquivo_filtro(nome);
        int grupos = jobs;
        if (tamanho == 0) grupos = 1;
        if (grupos > qtd_arquivos + jobs) grupos = jobs;
        trabalhos = calloc(grupos, sizeof(TrabalhoFiltro));
        qtd_trabalhos = grupos;
        cap_trabalhos = grupos;
        for (int g = 0; g < grupos; g++) {
            trabalhos[g].segs = malloc(sizeof(SegmentoFiltro));
            trabalhos[g].qtd_segs = 1;
            trabalhos[g].segs[0].nome = nome;
            trabalhos[g].segs[0].inicio = tamanho * g / grupos;
            trabalhos[g].segs[0].fim = tamanho * (g + 1) / grupos;
        }
    } else {
        int grupos = jobs < qtd_arquivos ? jobs : qtd_arquivos;
        trabalhos = calloc(grupos, sizeof(TrabalhoFiltro));
        qtd_trabalhos = grupos;
        cap_trabalhos = grupos;
        int base = qtd_arquivos / grupos;
        int resto = qtd_arquivos % grupos;
        int proximo = 0;
        for (int g = 0; g < grupos; g++) {
            int qtd = base + (g < resto ? 1 : 0);
            trabalhos[g].segs = malloc(qtd * sizeof(SegmentoFiltro));
            trabalhos[g].qtd_segs = qtd;
            for (int i = 0; i < qtd; i++) {
                trabalhos[g].segs[i].nome = readline_argv[proximo];
                trabalhos[g].segs[i].inicio = 0;
                trabalhos[g].segs[i].fim = LONG_MAX;
                proximo++;
            }
        }
    }
    (void)cap_trabalhos;

    fflush(stdout);
    for (int i = 0; i < qtd_trabalhos; i++) {
        char modelo[] = "/tmp/minidrom-filtro-XXXXXX";
        int fd = mkstemp(modelo);
        if (fd < 0) {
            erro_local(ctx_linha, ctx_coluna, "não foi possível criar arquivo temporário");
        }
        close(fd);
        trabalhos[i].temp = strdup(modelo);
        trabalhos[i].pid = fork();
        if (trabalhos[i].pid == 0) {
            int fd_temp = open(trabalhos[i].temp, O_WRONLY | O_TRUNC);
            if (fd_temp >= 0) {
                dup2(fd_temp, STDOUT_FILENO);
                close(fd_temp);
            }
            int st = executar_trabalho_filtro(bloco, imprimir, trabalhos[i].segs,
                                              trabalhos[i].qtd_segs, NULL);
            fflush(stdout);
            _exit(st);
        }
        if (trabalhos[i].pid < 0) {
            erro_local(ctx_linha, ctx_coluna, "não foi possível criar processo trabalhador");
        }
    }

    int status_principal = 0;
    int primeiro_falha = -1;
    for (int i = 0; i < qtd_trabalhos; i++) {
        int st = 0;
        pid_t resultado_espera;
        do {
            resultado_espera = waitpid(trabalhos[i].pid, &st, 0);
        } while (resultado_espera < 0 && errno == EINTR);
        int falhou = 0;
        int codigo_falha = 1;
        if (resultado_espera < 0) {
            falhou = 1;
        } else if (WIFEXITED(st) && WEXITSTATUS(st) != 0) {
            falhou = 1;
            codigo_falha = WEXITSTATUS(st);
        } else if (WIFSIGNALED(st)) {
            falhou = 1;
        }
        if (falhou && primeiro_falha < 0) {
            primeiro_falha = i;
            status_principal = codigo_falha;
        }
    }

    for (int i = 0; i < qtd_trabalhos; i++) {
        if (primeiro_falha < 0 || i <= primeiro_falha) {
            FILE* in = fopen(trabalhos[i].temp, "r");
            if (in) {
                char buf[8192];
                size_t n;
                while ((n = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, n, stdout);
                fclose(in);
            }
        }
        unlink(trabalhos[i].temp);
        free(trabalhos[i].temp);
        free(trabalhos[i].segs);
    }
    free(trabalhos);
    return sv_new_iv(status_principal);
}

static SV* avaliar_exit(NoAST* no) {
    long codigo = 0;
    if (no->dados.unario.expr) {
        SV* bruto = avaliar(no->dados.unario.expr);
        SV* valor = sv_copiar(bruto);
        sv_2iv(valor);
        codigo = valor->u.iv;
        sv_dec(valor);
        sv_dec(bruto);
    }
    exit((int)codigo);
}

static SV* avaliar_como_lista(NoAST* expr) {
    SV* valor = expr ? avaliar(expr) : var_buscar("$_");
    if (valor->flags & SV_AVOK) return valor;
    AV* av = av_new();
    av_push(av, valor);
    sv_dec(valor);
    return sv_new_av(av);
}

static SV* obter_alvo_array(NoAST* alvo, const char* builtin) {
    if (!alvo) return var_buscar("@ARGV");
    if (alvo->tipo != AST_VAR || alvo->dados.variavel[0] != '@') {
        erro_local(ctx_linha, ctx_coluna, "%s espera uma variável array", builtin);
    }
    return avaliar(alvo);
}

static regex_t* obter_regex_compilada(NoAST* no, const char* padrao, int icase);

static const char* texto_de_sv(SV* sv, char** copia_out) {
    *copia_out = NULL;
    if (sv->flags & SV_POK) return sv->u.pv;
    *copia_out = sv_str(sv);
    return *copia_out;
}

static int padrao_eh_literal(const char* padrao) {
    if (!padrao || padrao[0] == '\0') return 0;
    for (const char* p = padrao; *p != '\0'; p++) {
        if (strchr(".^$|?*+()[]{}\\", *p) != NULL) return 0;
    }
    return 1;
}

static SV* avaliar_split(NoAST* no) {
    SV* texto_sv = no->dados.split.texto ? avaliar(no->dados.split.texto)
                                          : var_buscar("$_");
    char* copia_texto = NULL;
    const char* texto = texto_de_sv(texto_sv, &copia_texto);
    long limite = 0;
    if (no->dados.split.limite) {
        SV* limite_bruto = avaliar(no->dados.split.limite);
        SV* limite_sv = sv_copiar(limite_bruto);
        sv_2iv(limite_sv);
        limite = limite_sv->u.iv;
        sv_dec(limite_sv);
        sv_dec(limite_bruto);
    }

    AV* av = av_new();
    size_t n = strlen(texto);
    if (n == 0) {
        free(copia_texto);
        sv_dec(texto_sv);
        return sv_new_av(av);
    }

    if (!no->dados.split.padrao) {
        for (size_t i = 0; i < n; i++) {
            if (limite > 0 && av->qtd >= limite - 1) {
                SV* resto = sv_new_pv(texto + i);
                av_push(av, resto);
                sv_dec(resto);
                break;
            }
            char campo[2] = {texto[i], '\0'};
            SV* item = sv_new_pv(campo);
            av_push(av, item);
            sv_dec(item);
        }
        sv_dec(texto_sv);
        free(copia_texto);
        return sv_new_av(av);
    }

    char* padrao = NULL;
    int padrao_eh_regex = 0;
    if (no->dados.split.padrao->tipo == AST_REGEX) {
        padrao_eh_regex = 1;
    } else {
        SV* padrao_sv = avaliar(no->dados.split.padrao);
        padrao = sv_str(padrao_sv);
        sv_dec(padrao_sv);
    }

    if (!padrao_eh_regex && strcmp(padrao, " ") == 0) {
        size_t pos = 0;
        while (pos < n && isspace((unsigned char)texto[pos])) pos++;
        while (pos < n) {
            if (limite > 0 && av->qtd >= limite - 1) {
                SV* resto = sv_new_pv(texto + pos);
                av_push(av, resto);
                sv_dec(resto);
                break;
            }
            size_t fim = pos;
            while (fim < n && !isspace((unsigned char)texto[fim])) fim++;
            size_t tam = fim - pos;
            char* campo = malloc(tam + 1);
            memcpy(campo, texto + pos, tam);
            campo[tam] = '\0';
            SV* item = sv_new_pv(campo);
            free(campo);
            av_push(av, item);
            sv_dec(item);
            pos = fim;
            while (pos < n && isspace((unsigned char)texto[pos])) pos++;
        }
        free(padrao);
        free(copia_texto);
        sv_dec(texto_sv);
        return sv_new_av(av);
    }

    const char* padrao_efetivo = padrao_eh_regex
                                     ? no->dados.split.padrao->dados.regex_expr.padrao
                                     : padrao;
    int padrao_literal = padrao_eh_literal(padrao_efetivo);
    regex_t* re = NULL;
    int re_eh_cache = 0;
    if (!padrao_literal) {
        if (padrao_eh_regex) {
            re = obter_regex_compilada(no->dados.split.padrao, padrao_efetivo, 0);
            re_eh_cache = 1;
        } else {
            re = malloc(sizeof(regex_t));
            compilar_regex(re, padrao_efetivo, 0);
        }
    }
    size_t* inicios = NULL;
    size_t* fins = NULL;
    int qtd_matches = 0;
    int cap_matches = 0;
    size_t pos = 0;
    while (pos <= n) {
        size_t ini;
        size_t fim;
        if (padrao_literal) {
            const char* achado = strstr(texto + pos, padrao_efetivo);
            if (!achado) break;
            ini = (size_t)(achado - texto);
            fim = ini + strlen(padrao_efetivo);
        } else {
            regmatch_t pm[1];
            if (regexec(re, texto + pos, 1, pm, 0) != 0) break;
            ini = pos + (size_t)pm[0].rm_so;
            fim = pos + (size_t)pm[0].rm_eo;
        }
        if (qtd_matches == cap_matches) {
            cap_matches = cap_matches ? cap_matches * 2 : 8;
            inicios = realloc(inicios, cap_matches * sizeof(size_t));
            fins = realloc(fins, cap_matches * sizeof(size_t));
        }
        inicios[qtd_matches] = ini;
        fins[qtd_matches] = fim;
        qtd_matches++;
        if (fim == ini) {
            if (fim >= n) break;
            pos = fim + 1;
        } else {
            pos = fim;
            if (pos >= n) break;
        }
    }
    if (re && !re_eh_cache) {
        regfree(re);
        free(re);
    }

    int usar_matches = qtd_matches;
    if (limite > 0 && usar_matches > limite - 1) usar_matches = (int)(limite - 1);
    size_t anterior = 0;
    for (int i = 0; i < usar_matches; i++) {
        size_t tam = inicios[i] - anterior;
        if (!(limite == 0 || limite < 0) && i == usar_matches) break;
        char* campo = malloc(tam + 1);
        memcpy(campo, texto + anterior, tam);
        campo[tam] = '\0';
        SV* item = sv_new_pv(campo);
        free(campo);
        av_push(av, item);
        sv_dec(item);
        anterior = fins[i];
    }
    {
        char* campo = strdup(texto + anterior);
        SV* item = sv_new_pv(campo);
        free(campo);
        av_push(av, item);
        sv_dec(item);
    }
    if (limite > 0) {
        while (av->qtd > limite) {
            SV* ultimo = av->elementos[av->qtd - 1];
            av->qtd--;
            sv_dec(ultimo);
        }
    } else if (limite == 0) {
        while (av->qtd > 0) {
            SV* ultimo = av->elementos[av->qtd - 1];
            char* t = sv_str(ultimo);
            int vazio = t[0] == '\0';
            free(t);
            if (!vazio) break;
            av->qtd--;
            sv_dec(ultimo);
        }
    }

    free(inicios);
    free(fins);
    free(padrao);
    free(copia_texto);
    sv_dec(texto_sv);
    return sv_new_av(av);
}

static SV* avaliar_join(NoAST* no) {
    SV* sep_sv = avaliar(no->dados.join.separador);
    char* separador = sv_str(sep_sv);
    SV* lista = avaliar_como_lista(no->dados.join.lista);

    size_t cap = 64;
    size_t len = 0;
    char* saida = malloc(cap);
    saida[0] = '\0';
    for (int i = 0; i < lista->u.av->qtd; i++) {
        if (i > 0) anexar_bytes(&saida, &len, &cap, separador, strlen(separador));
        char* item = sv_str(lista->u.av->elementos[i]);
        anexar_bytes(&saida, &len, &cap, item, strlen(item));
        free(item);
    }

    free(separador);
    sv_dec(sep_sv);
    sv_dec(lista);
    SV* resultado = sv_new_pv(saida);
    free(saida);
    return resultado;
}

static void substr_intervalo(const char* texto, long desloc, NoAST* tamanho_no,
                             size_t* ini_out, size_t* fim_out) {
    long n = (long)strlen(texto);
    long ini = desloc;
    if (ini < 0) ini += n;
    if (ini < 0) ini = 0;
    if (ini > n) ini = n;

    long fim = n;
    if (tamanho_no) {
        SV* tam_bruto = avaliar(tamanho_no);
        SV* tam_sv = sv_copiar(tam_bruto);
        sv_2iv(tam_sv);
        long tam = tam_sv->u.iv;
        sv_dec(tam_sv);
        sv_dec(tam_bruto);
        if (tam >= 0) {
            fim = ini + tam;
        } else {
            fim = n + tam;
        }
        if (fim < ini) fim = ini;
        if (fim > n) fim = n;
    }
    *ini_out = (size_t)ini;
    *fim_out = (size_t)fim;
}

static SV* avaliar_substr(NoAST* no) {
    if (no->dados.substr.substituicao) {
        NoAST* alvo_expr = no->dados.substr.texto;
        if (alvo_expr->tipo == AST_VAR && alvo_expr->dados.variavel[0] != '$') {
            erro_local(ctx_linha, ctx_coluna, "substr com substituição espera uma variável escalar");
        }
        if (alvo_expr->tipo != AST_VAR && alvo_expr->tipo != AST_INDEX &&
            alvo_expr->tipo != AST_HASH) {
            erro_local(ctx_linha, ctx_coluna, "substr com substituição espera uma variável");
        }
        SV* valor = avaliar(alvo_expr);
        char* atual = sv_str(valor);
        size_t ini, fim;
        substr_intervalo(atual, 0, NULL, &ini, &fim);
        SV* desloc_bruto = avaliar(no->dados.substr.desloc);
        SV* desloc_sv = sv_copiar(desloc_bruto);
        sv_2iv(desloc_sv);
        long desloc = desloc_sv->u.iv;
        sv_dec(desloc_sv);
        sv_dec(desloc_bruto);
        substr_intervalo(atual, desloc, no->dados.substr.tamanho, &ini, &fim);
        SV* repl_sv = avaliar(no->dados.substr.substituicao);
        char* repl = sv_str(repl_sv);

        size_t tam_removido = fim - ini;
        char* removido = malloc(tam_removido + 1);
        memcpy(removido, atual + ini, tam_removido);
        removido[tam_removido] = '\0';

        size_t cap = strlen(atual) + strlen(repl) + 1;
        size_t len = 0;
        char* saida = malloc(cap);
        saida[0] = '\0';
        anexar_bytes(&saida, &len, &cap, atual, ini);
        anexar_bytes(&saida, &len, &cap, repl, strlen(repl));
        anexar_bytes(&saida, &len, &cap, atual + fim, strlen(atual) - fim);

        SV* novo = sv_new_pv(saida);
        sv_set(valor, novo);
        sv_dec(novo);
        free(repl);
        sv_dec(repl_sv);
        free(atual);
        free(saida);
        sv_dec(valor);
        SV* resultado = sv_new_pv(removido);
        free(removido);
        return resultado;
    }

    SV* texto_sv = avaliar(no->dados.substr.texto);
    char* texto = sv_str(texto_sv);
    SV* desloc_bruto = avaliar(no->dados.substr.desloc);
    SV* desloc_sv = sv_copiar(desloc_bruto);
    sv_2iv(desloc_sv);
    long desloc = desloc_sv->u.iv;
    sv_dec(desloc_sv);
    sv_dec(desloc_bruto);
    size_t ini, fim;
    substr_intervalo(texto, desloc, no->dados.substr.tamanho, &ini, &fim);
    char* resultado_txt = malloc(fim - ini + 1);
    memcpy(resultado_txt, texto + ini, fim - ini);
    resultado_txt[fim - ini] = '\0';
    SV* resultado = sv_new_pv(resultado_txt);
    free(resultado_txt);
    free(texto);
    sv_dec(texto_sv);
    return resultado;
}

static SV* avaliar_index_op(NoAST* no) {
    SV* texto_sv = avaliar(no->dados.index_op.texto);
    SV* trecho_sv = avaliar(no->dados.index_op.trecho);
    char* texto = sv_str(texto_sv);
    char* trecho = sv_str(trecho_sv);
    long n = (long)strlen(texto);
    long m = (long)strlen(trecho);
    long posicao = no->dados.index_op.ultimo ? n : 0;
    if (no->dados.index_op.posicao) {
        SV* pos_bruto = avaliar(no->dados.index_op.posicao);
        SV* pos_sv = sv_copiar(pos_bruto);
        sv_2iv(pos_sv);
        posicao = pos_sv->u.iv;
        sv_dec(pos_sv);
        sv_dec(pos_bruto);
    }

    long resultado = -1;
    if (m == 0) {
        resultado = no->dados.index_op.ultimo ? (posicao < 0 ? 0 : posicao) : (posicao < 0 ? 0 : posicao);
        if (resultado > n) resultado = n;
    } else if (!no->dados.index_op.ultimo) {
        long inicio = posicao < 0 ? 0 : posicao;
        if (inicio <= n - m) {
            char* achado = strstr(texto + inicio, trecho);
            if (achado) resultado = (long)(achado - texto);
        }
    } else {
        long limite = posicao;
        if (limite > n - m) limite = n - m;
        if (limite >= 0) {
            for (long i = limite; i >= 0; i--) {
                if (memcmp(texto + i, trecho, (size_t)m) == 0) {
                    resultado = i;
                    break;
                }
            }
        }
    }

    free(texto);
    free(trecho);
    sv_dec(texto_sv);
    sv_dec(trecho_sv);
    return sv_new_iv(resultado);
}

static SV* avaliar_push_unshift(NoAST* no, int eh_unshift) {
    const char* nome = eh_unshift ? "unshift" : "push";
    SV* arr_sv = obter_alvo_array(no->dados.lista_op.alvo, nome);
    if (!(arr_sv->flags & SV_AVOK)) {
        erro_local(ctx_linha, ctx_coluna, "%s espera um array", nome);
    }
    SV* valores = avaliar(no->dados.lista_op.valores);
    AV* vals = valores->flags & SV_AVOK ? valores->u.av : NULL;

    if (!eh_unshift) {
        if (vals) {
            for (int i = 0; i < vals->qtd; i++) av_push(arr_sv->u.av, vals->elementos[i]);
        } else {
            av_push(arr_sv->u.av, valores);
        }
    } else {
        int qtd_vals = vals ? vals->qtd : 1;
        AV* av = arr_sv->u.av;
        av_reservar(av, av->qtd + qtd_vals);
        memmove(av->elementos + qtd_vals, av->elementos,
                av->qtd * sizeof(SV*));
        for (int i = 0; i < qtd_vals; i++) {
            SV* item = vals ? vals->elementos[i] : valores;
            av->elementos[i] = sv_inc(item);
        }
        av->qtd += qtd_vals;
    }

    long total = arr_sv->u.av->qtd;
    sv_dec(valores);
    sv_dec(arr_sv);
    return sv_new_iv(total);
}

static SV* avaliar_pop_shift(NoAST* no, int eh_shift) {
    const char* nome = eh_shift ? "shift" : "pop";
    SV* arr_sv = obter_alvo_array(no->dados.alvo_op.alvo, nome);
    if (!(arr_sv->flags & SV_AVOK)) {
        erro_local(ctx_linha, ctx_coluna, "%s espera um array", nome);
    }
    AV* av = arr_sv->u.av;
    if (av->qtd == 0) {
        sv_dec(arr_sv);
        return sv_new_undef();
    }

    SV* resultado;
    if (eh_shift) {
        resultado = sv_inc(av->elementos[0]);
        sv_dec(av->elementos[0]);
        memmove(av->elementos, av->elementos + 1,
                (av->qtd - 1) * sizeof(SV*));
        av->qtd--;
    } else {
        resultado = sv_inc(av->elementos[av->qtd - 1]);
        sv_dec(av->elementos[av->qtd - 1]);
        av->qtd--;
    }
    sv_dec(arr_sv);
    return resultado;
}

static SV* avaliar_reverse(NoAST* no) {
    SV* valor = avaliar(no->dados.unario.expr);
    if (valor->flags & SV_AVOK) {
        AV* av = av_new();
        for (int i = valor->u.av->qtd - 1; i >= 0; i--) {
            av_push(av, valor->u.av->elementos[i]);
        }
        sv_dec(valor);
        return sv_new_av(av);
    }

    char* texto = sv_str(valor);
    size_t n = strlen(texto);
    char* invertido = malloc(n + 1);
    for (size_t i = 0; i < n; i++) invertido[i] = texto[n - 1 - i];
    invertido[n] = '\0';
    SV* resultado = sv_new_pv(invertido);
    free(invertido);
    free(texto);
    sv_dec(valor);
    return resultado;
}

static SV* avaliar_sort(NoAST* no) {
    SV* lista = avaliar(no->dados.sort_stmt.lista);
    if (!(lista->flags & SV_AVOK)) {
        erro_local(ctx_linha, ctx_coluna, "sort espera uma lista");
    }

    int qtd = lista->u.av->qtd;
    SV** elems = NULL;
    if (qtd > 0) {
        elems = malloc(qtd * sizeof(SV*));
        for (int i = 0; i < qtd; i++) elems[i] = lista->u.av->elementos[i];
        for (int i = 1; i < qtd; i++) {
            SV* atual = elems[i];
            int j = i - 1;
            while (j >= 0) {
                int cmp;
                if (no->dados.sort_stmt.bloco) {
                    var_guardar("$a", elems[j]);
                    var_guardar("$b", atual);
                    SV* r_bruto = executar(no->dados.sort_stmt.bloco);
                    SV* r = sv_copiar(r_bruto);
                    sv_2nv(r);
                    double c = r->u.nv;
                    sv_dec(r);
                    sv_dec(r_bruto);
                    cmp = c > 0 ? 1 : (c < 0 ? -1 : 0);
                } else {
                    cmp = comparar_sv_str(elems[j], atual);
                }
                if (cmp <= 0) break;
                elems[j + 1] = elems[j];
                j--;
            }
            elems[j + 1] = atual;
        }
    }

    AV* av = av_new();
    for (int i = 0; i < qtd; i++) av_push(av, elems[i]);
    free(elems);
    sv_dec(lista);
    return sv_new_av(av);
}

static SV* avaliar_logico(NoAST* no) {
    TokenType op = no->dados.logico.op;
    SV* esq = avaliar(no->dados.logico.esq);
    int verdade = sv_truth(esq);

    if (((op == TOK_AND || op == TOK_AND_WORD) && !verdade) ||
        ((op == TOK_OR || op == TOK_OR_WORD) && verdade)) return esq;

    sv_dec(esq);
    return avaliar(no->dados.logico.dir);
}

static SV* avaliar_ternario(NoAST* no) {
    SV* cond = avaliar(no->dados.ternario.cond);
    int verdade = sv_truth(cond);
    sv_dec(cond);
    return avaliar(verdade ? no->dados.ternario.sim : no->dados.ternario.nao);
}

static SV* avaliar_incremento(NoAST* no) {
    NoAST* alvo = no->dados.incremento.alvo;
    if (alvo->tipo != AST_VAR || alvo->dados.variavel[0] != '$') {
        erro_local(ctx_linha, ctx_coluna, "++/-- exigem uma variável escalar");
        exit(EXIT_FAILURE);
    }

    SV* atual = avaliar(alvo);
    SV* antigo = sv_new_undef();
    sv_set(antigo, atual);

    int delta = no->dados.incremento.op == TOK_INC ? 1 : -1;
    if (atual->flags & SV_NOK) {
        atual->u.nv += delta;
    } else {
        sv_2iv(atual);
        atual->u.iv += delta;
        atual->flags = SV_IOK;
    }

    var_guardar(alvo->dados.variavel, atual);

    if (no->dados.incremento.prefixo) {
        sv_dec(antigo);
        SV* resultado = sv_inc(atual);
        sv_dec(atual);
        return resultado;
    }

    sv_dec(atual);
    return antigo;
}

static SV* avaliar_op_bin(NoAST* no) {
    TokenType op = no->dados.op_bin.op;
    int linha_op = ctx_linha;
    int coluna_op = ctx_coluna;
    SV* esq = avaliar(no->dados.op_bin.esq);
    SV* dir = avaliar(no->dados.op_bin.dir);
    SV* resultado = NULL;

    ctx_linha = linha_op;
    ctx_coluna = coluna_op;
    ctx_operador = nome_token(op);

    if (op == TOK_DOT) {
        char* a = sv_str(esq);
        char* b = sv_str(dir);
        char* texto = malloc(strlen(a) + strlen(b) + 1);
        strcpy(texto, a);
        strcat(texto, b);
        resultado = sv_new_pv(texto);
        free(texto);
        free(a);
        free(b);
        sv_dec(esq);
        sv_dec(dir);
        return resultado;
    }

    if (op == TOK_MOD) {
        SV* esq_num = sv_copiar(esq);
        SV* dir_num = sv_copiar(dir);
        sv_2iv(esq_num);
        sv_2iv(dir_num);
        if (dir_num->u.iv == 0) {
            erro_local(ctx_linha, ctx_coluna, "divisão por zero");
            exit(EXIT_FAILURE);
        }
        resultado = sv_new_iv(esq_num->u.iv % dir_num->u.iv);
        sv_dec(esq_num);
        sv_dec(dir_num);
        sv_dec(esq);
        sv_dec(dir);
        return resultado;
    }

    if (op == TOK_EQSTR || op == TOK_NEQSTR || op == TOK_LTSTR ||
        op == TOK_LESTR || op == TOK_GTSTR || op == TOK_GESTR ||
        op == TOK_CMP) {
        char* a = sv_str(esq);
        char* b = sv_str(dir);
        int cmp = strcmp(a, b);
        int resultado_iv = 0;
        switch (op) {
            case TOK_EQSTR: resultado_iv = cmp == 0; break;
            case TOK_NEQSTR: resultado_iv = cmp != 0; break;
            case TOK_LTSTR: resultado_iv = cmp < 0; break;
            case TOK_LESTR: resultado_iv = cmp <= 0; break;
            case TOK_GTSTR: resultado_iv = cmp > 0; break;
            case TOK_GESTR: resultado_iv = cmp >= 0; break;
            case TOK_CMP: resultado_iv = (cmp > 0) - (cmp < 0); break;
            default: resultado_iv = 0; break;
        }
        free(a);
        free(b);
        sv_dec(esq);
        sv_dec(dir);
        return sv_new_iv(resultado_iv);
    }

    SV* esq_num = sv_copiar(esq);
    SV* dir_num = sv_copiar(dir);
    sv_2nv(esq_num);
    sv_2nv(dir_num);
    double a = esq_num->u.nv;
    double b = dir_num->u.nv;

    switch (op) {
        case TOK_PLUS: resultado = sv_new_nv(a + b); break;
        case TOK_MINUS: resultado = sv_new_nv(a - b); break;
        case TOK_MULT: resultado = sv_new_nv(a * b); break;
        case TOK_DIV:
            if (b == 0.0) {
                erro_local(ctx_linha, ctx_coluna, "divisão por zero");
                exit(EXIT_FAILURE);
            }
            resultado = sv_new_nv(a / b);
            break;
        case TOK_EQ: resultado = sv_new_iv(a == b); break;
        case TOK_NEQ: resultado = sv_new_iv(a != b); break;
        case TOK_LT: resultado = sv_new_iv(a < b); break;
        case TOK_GT: resultado = sv_new_iv(a > b); break;
        case TOK_LE: resultado = sv_new_iv(a <= b); break;
        case TOK_GE: resultado = sv_new_iv(a >= b); break;
        case TOK_SPACESHIP: resultado = sv_new_iv((a > b) - (a < b)); break;
        default:
            erro_local(ctx_linha, ctx_coluna, "operador desconhecido");
            exit(EXIT_FAILURE);
    }
    sv_dec(esq_num);
    sv_dec(dir_num);
    sv_dec(esq);
    sv_dec(dir);
    return resultado;
}

static SV* avaliar_lista(NoAST* no) {
    AV* av = av_new();
    for (int i = 0; i < no->dados.lista.qtd; i++) {
        SV* item = avaliar(no->dados.lista.elementos[i]);
        av_push(av, item);
        sv_dec(item);
    }
    return sv_new_av(av);
}

static void definir_capturas(const char* texto, regmatch_t* pm, int ok, int ngroups) {
    int limite = ok ? ngroups : 0;
    if (limite > 9) limite = 9;
    if (limite < 0) limite = 0;
    if (limite == 0 && capturas_estao_limpas) return;
    for (int i = 1; i <= 9; i++) {
        char nome[3] = {'$', (char)('0' + i), '\0'};
        SV* valor;
        if (i <= limite && pm && pm[i].rm_so >= 0) {
            size_t n = (size_t)(pm[i].rm_eo - pm[i].rm_so);
            char* cap = malloc(n + 1);
            memcpy(cap, texto + pm[i].rm_so, n);
            cap[n] = '\0';
            valor = sv_new_pv(cap);
            free(cap);
        } else {
            valor = sv_new_undef();
        }
        var_guardar(nome, valor);
        sv_dec(valor);
    }
    capturas_estao_limpas = limite == 0;
}

static void compilar_regex(regex_t* re, const char* padrao, int icase) {
    int rc = regcomp(re, padrao, REG_EXTENDED | (icase ? REG_ICASE : 0));
    if (rc != 0) {
        char msg[256];
        regerror(rc, re, msg, sizeof(msg));
        erro_local(ctx_linha, ctx_coluna, "regex inválida: %s", msg);
    }
}

static regex_t* obter_regex_compilada(NoAST* no, const char* padrao, int icase) {
    if (no->re_cache) return no->re_cache;
    regex_t* re = malloc(sizeof(regex_t));
    compilar_regex(re, padrao, icase);
    no->re_cache = re;
    return re;
}

static char* expandir_substituicao(const char* repl, const char* texto, regmatch_t* pm) {
    size_t cap = strlen(repl) + 64;
    size_t len = 0;
    char* saida = malloc(cap);
    saida[0] = '\0';
    for (const char* p = repl; *p != '\0';) {
        if (*p == '\\' && p[1] != '\0') {
            p++;
            char c;
            switch (*p) {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                case 'r': c = '\r'; break;
                default: c = *p; break;
            }
            anexar_bytes(&saida, &len, &cap, &c, 1);
            p++;
        } else if (*p == '$' && isdigit((unsigned char)p[1]) && p[1] != '0') {
            int d = p[1] - '0';
            if (pm && pm[d].rm_so >= 0) {
                anexar_bytes(&saida, &len, &cap, texto + pm[d].rm_so,
                             (size_t)(pm[d].rm_eo - pm[d].rm_so));
            }
            p += 2;
        } else {
            anexar_bytes(&saida, &len, &cap, p, 1);
            p++;
        }
    }
    return saida;
}

static SV* avaliar_substituicao(NoAST* alvo_expr, NoAST* subst) {
    SV* valor;
    if (!alvo_expr) {
        valor = var_buscar("$_");
    } else {
        if (alvo_expr->tipo == AST_VAR && alvo_expr->dados.variavel[0] != '$') {
            erro_local(ctx_linha, ctx_coluna, "substituição espera uma variável escalar");
        }
        if (alvo_expr->tipo != AST_VAR && alvo_expr->tipo != AST_INDEX &&
            alvo_expr->tipo != AST_HASH) {
            erro_local(ctx_linha, ctx_coluna, "substituição espera uma variável");
        }
        valor = avaliar(alvo_expr);
    }

    char* copia_atual = NULL;
    const char* atual = texto_de_sv(valor, &copia_atual);
    const char* flags = subst->dados.subst.flags;
    int icase = strchr(flags, 'i') != NULL;
    int global = strchr(flags, 'g') != NULL;
    int padrao_literal = !icase && padrao_eh_literal(subst->dados.subst.padrao);
    regex_t* re = padrao_literal ? NULL
                                   : obter_regex_compilada(subst, subst->dados.subst.padrao, icase);

    size_t cap = strlen(atual) + 64;
    size_t len = 0;
    char* saida = malloc(cap);
    saida[0] = '\0';
    size_t n = strlen(atual);
    int total = 0;

    if (global) {
        size_t pos = 0;
        while (pos <= n) {
            regmatch_t pm[10];
            if (padrao_literal) {
                const char* achado = strstr(atual + pos, subst->dados.subst.padrao);
                if (!achado) break;
                pm[0].rm_so = (regoff_t)(achado - (atual + pos));
                pm[0].rm_eo = pm[0].rm_so + (regoff_t)strlen(subst->dados.subst.padrao);
                for (int i = 1; i < 10; i++) pm[i].rm_so = pm[i].rm_eo = -1;
            } else if (regexec(re, atual + pos, 10, pm, 0) != 0) {
                break;
            }
            size_t ini = pos + (size_t)pm[0].rm_so;
            size_t fim = pos + (size_t)pm[0].rm_eo;
            anexar_bytes(&saida, &len, &cap, atual + pos, ini - pos);
            char* exp = expandir_substituicao(subst->dados.subst.substituicao,
                                                atual + pos, pm);
            anexar_bytes(&saida, &len, &cap, exp, strlen(exp));
            free(exp);
            definir_capturas(atual + pos, pm, 1, padrao_literal ? 0 : (int)re->re_nsub);
            total++;
            if (fim == ini) {
                if (fim < n) {
                    anexar_bytes(&saida, &len, &cap, atual + fim, 1);
                    pos = fim + 1;
                } else {
                    break;
                }
            } else {
                pos = fim;
                if (pos >= n) break;
            }
        }
        anexar_bytes(&saida, &len, &cap, atual + pos, n - pos);
    } else {
        regmatch_t pm[10];
        int achou = 0;
        if (padrao_literal) {
            const char* achado = strstr(atual, subst->dados.subst.padrao);
            if (achado) {
                pm[0].rm_so = (regoff_t)(achado - atual);
                pm[0].rm_eo = pm[0].rm_so + (regoff_t)strlen(subst->dados.subst.padrao);
                for (int i = 1; i < 10; i++) pm[i].rm_so = pm[i].rm_eo = -1;
                achou = 1;
            }
        } else {
            achou = regexec(re, atual, 10, pm, 0) == 0;
        }
        if (achou) {
            anexar_bytes(&saida, &len, &cap, atual, (size_t)pm[0].rm_so);
            char* exp = expandir_substituicao(subst->dados.subst.substituicao,
                                                atual, pm);
            anexar_bytes(&saida, &len, &cap, exp, strlen(exp));
            free(exp);
            definir_capturas(atual, pm, 1, padrao_literal ? 0 : (int)re->re_nsub);
            total = 1;
            anexar_bytes(&saida, &len, &cap, atual + pm[0].rm_eo,
                         n - (size_t)pm[0].rm_eo);
        } else {
            definir_capturas(atual, NULL, 0, 0);
            anexar_bytes(&saida, &len, &cap, atual, n);
        }
    }

    SV* novo = sv_new_pv(saida);
    sv_set(valor, novo);
    sv_dec(novo);
    free(copia_atual);
    free(saida);
    sv_dec(valor);
    return sv_new_iv(total);
}

static SV* avaliar_match_op(NoAST* no) {
    NoAST* pad = no->dados.match_op.padrao;
    if (pad->tipo == AST_SUBST) {
        return avaliar_substituicao(no->dados.match_op.alvo, pad);
    }

    SV* alvo = avaliar(no->dados.match_op.alvo);
    char* copia_texto = NULL;
    const char* texto = texto_de_sv(alvo, &copia_texto);
    if (padrao_eh_literal(pad->dados.regex_expr.padrao)) {
        int ok_literal = strstr(texto, pad->dados.regex_expr.padrao) != NULL;
        definir_capturas(texto, NULL, ok_literal, 0);
        free(copia_texto);
        sv_dec(alvo);
        return sv_new_iv(no->dados.match_op.op == TOK_NOTMATCH ? !ok_literal : ok_literal);
    }
    regex_t* re = obter_regex_compilada(pad, pad->dados.regex_expr.padrao, 0);
    regmatch_t pm[10];
    int ok = regexec(re, texto, 10, pm, 0) == 0;
    definir_capturas(texto, pm, ok, ok ? (int)re->re_nsub : 0);
    free(copia_texto);
    sv_dec(alvo);
    return sv_new_iv(no->dados.match_op.op == TOK_NOTMATCH ? !ok : ok);
}

static SV* avaliar_match(NoAST* no) {
    SV* alvo = avaliar(no->dados.match.alvo);
    char* copia_texto = NULL;
    const char* texto = texto_de_sv(alvo, &copia_texto);
    regex_t* re = obter_regex_compilada(no, no->dados.match.padrao, 0);
    regmatch_t pm[10];
    int ok = regexec(re, texto, 10, pm, 0) == 0;
    definir_capturas(texto, pm, ok, ok ? (int)re->re_nsub : 0);

    SV* under = sv_new_pv(texto);
    var_guardar("$_", under);
    sv_dec(under);
    free(copia_texto);
    sv_dec(alvo);
    return sv_new_iv(ok);
}

static SV* avaliar_index(NoAST* no) {
    SV* alvo = avaliar(no->dados.index.alvo);
    SV* indice_bruto = avaliar(no->dados.index.indice);
    SV* indice = sv_copiar(indice_bruto);
    sv_2iv(indice);
    long i = indice->u.iv;
    sv_dec(indice_bruto);

    if (alvo->flags & SV_AVOK) {
        if (i < 0 || i >= alvo->u.av->qtd) {
            erro_local(ctx_linha, ctx_coluna, "índice fora do array");
            exit(EXIT_FAILURE);
        }
        SV* resultado = sv_inc(alvo->u.av->elementos[i]);
        sv_dec(indice);
        sv_dec(alvo);
        return resultado;
    }

    if (alvo->flags & SV_POK) {
        size_t n = strlen(alvo->u.pv);
        SV* resultado;
        if (i >= 0 && (size_t)i < n) {
            char letra[2] = { alvo->u.pv[i], '\0' };
            resultado = sv_new_pv(letra);
        } else {
            resultado = sv_new_pv("");
        }
        sv_dec(indice);
        sv_dec(alvo);
        return resultado;
    }

    erro_local(ctx_linha, ctx_coluna, "valor não indexável");
    exit(EXIT_FAILURE);
}

static SV* avaliar_hash(NoAST* no) {
    SV* alvo = avaliar(no->dados.hash.alvo);
    SV* chave = avaliar(no->dados.hash.chave);
    char* texto = sv_str(chave);
    SV* resultado = sv_new_pv("");

    if (alvo->flags & SV_HVOK) {
        HV* hv = alvo->u.hv;
        for (int i = 0; i < hv->qtd; i++) {
            if (strcmp(hv->itens[i].chave, texto) == 0) {
                sv_dec(resultado);
                resultado = sv_inc(hv->itens[i].valor);
                break;
            }
        }
    }

    free(texto);
    sv_dec(chave);
    sv_dec(alvo);
    return resultado;
}

static int profundidade_chamada = 0;

static SV* chamar_sub(char* nome, NoAST** args, int qtd) {
    NoAST* bloco = NULL;
    for (int i = qtd_subs - 1; i >= 0; i--) {
        if (strcmp(subs[i].nome, nome) == 0) {
            bloco = subs[i].bloco;
            break;
        }
    }
    if (!bloco) {
        erro_local(ctx_linha, ctx_coluna, "subrotina '%s' não encontrada", nome);
        exit(EXIT_FAILURE);
    }

    AV* argumentos = av_new();
    for (int i = 0; i < qtd; i++) {
        SV* arg = avaliar(args[i]);
        av_push(argumentos, arg);
        sv_dec(arg);
    }

    if (++profundidade_chamada > 512) {
        erro_local(ctx_linha, ctx_coluna,
                   "profundidade máxima de chamadas excedida");
    }

    int base = qtd_escopos;
    Escopo* salvos = NULL;
    int qtd_salvos = base > 1 ? base - 1 : 0;
    if (qtd_salvos > 0) {
        salvos = malloc(qtd_salvos * sizeof(Escopo));
        memcpy(salvos, &escopos[1], qtd_salvos * sizeof(Escopo));
    }
    qtd_escopos = 1;
    escopo_empilhar();
    SV* argsv = sv_new_av(argumentos);
    var_guardar_local("@_", argsv);
    sv_dec(argsv);

    if (qtd_retorno == cap_retorno) {
        cap_retorno = cap_retorno ? cap_retorno * 2 : 8;
        pilha_retorno = realloc(pilha_retorno, cap_retorno * sizeof(RetornoCtx*));
    }
    RetornoCtx* ctx = malloc(sizeof(RetornoCtx));
    pilha_retorno[qtd_retorno++] = ctx;

    SV* resultado = NULL;
    if (setjmp(ctx->jmp) == 0) {
        SV* ignorado = executar(bloco);
        sv_dec(ignorado);
    } else {
        resultado = ctx->valor;
        ctx->valor = NULL;
    }

    while (qtd_escopos > 1) escopo_desempilhar();
    qtd_escopos = base;
    if (salvos) {
        memcpy(&escopos[1], salvos, qtd_salvos * sizeof(Escopo));
        free(salvos);
    }
    free(ctx);
    qtd_retorno--;
    profundidade_chamada--;

    if (!resultado) resultado = sv_new_iv(0);
    return resultado;
}

static SV* avaliar_chamada(NoAST* no) {
    return chamar_sub(no->dados.chamada.nome,
                      no->dados.chamada.args,
                      no->dados.chamada.qtd_args);
}

static SV* avaliar_coletor(NoAST* no, int eh_map) {
    SV* lista = avaliar(no->dados.grep.lista);
    if (!(lista->flags & SV_AVOK)) {
        erro_local(ctx_linha, ctx_coluna, "grep/map esperam uma lista");
        exit(EXIT_FAILURE);
    }

    AV* saida = av_new();
    for (int i = 0; i < lista->u.av->qtd; i++) {
        SV* elemento = lista->u.av->elementos[i];
        var_guardar("$_", elemento);
        SV* r = executar(no->dados.grep.bloco);
        if (eh_map) av_push(saida, r);
        else if (sv_truth(r)) av_push(saida, elemento);
        sv_dec(r);
    }
    sv_dec(lista);
    return sv_new_av(saida);
}

static SV* avaliar(NoAST* no) {
    marcar_ctx(no);
    switch (no->tipo) {
        case AST_NUM: return sv_new_nv(no->dados.numero);
        case AST_UNDEF: return sv_new_undef();
        case AST_STR: return interpolar_string(no->dados.texto);
        case AST_STRLIT: return sv_new_pv(no->dados.texto);
        case AST_VAR: return var_buscar(no->dados.variavel);
        case AST_LISTA: return avaliar_lista(no);
        case AST_OP_BIN: return avaliar_op_bin(no);
        case AST_DEFOR: return avaliar_defor(no);
        case AST_ATRIBUICAO: return executar_atribuicao(no);
        case AST_OP_LOGICO: return avaliar_logico(no);
        case AST_TERNARIO: return avaliar_ternario(no);
        case AST_RANGE: return avaliar_range(no);
        case AST_INCREMENTO: return avaliar_incremento(no);
        case AST_MATCH: return avaliar_match(no);
        case AST_REGEX: return sv_new_pv(no->dados.regex_expr.padrao);
        case AST_MATCH_OP: return avaliar_match_op(no);
        case AST_SUBST: return avaliar_substituicao(NULL, no);
        case AST_INDEX: return avaliar_index(no);
        case AST_HASH: return avaliar_hash(no);
        case AST_CHAMADA: return avaliar_chamada(no);
        case AST_GREP: return avaliar_coletor(no, 0);
        case AST_MAP: return avaliar_coletor(no, 1);
        case AST_NOT: {
            SV* valor = avaliar(no->dados.unario.expr);
            int negado = !sv_truth(valor);
            sv_dec(valor);
            return sv_new_iv(negado);
        }
        case AST_DEFINED: return avaliar_defined(no);
        case AST_KEYS: return avaliar_keys_values(no, 0);
        case AST_VALUES: return avaliar_keys_values(no, 1);
        case AST_SORT: return avaliar_sort(no);
        case AST_LENGTH: return avaliar_length(no);
        case AST_EXISTS: return avaliar_exists(no);
        case AST_CHOMP: return avaliar_chomp(no);
        case AST_LC: return avaliar_lc_uc(no, 0);
        case AST_UC: return avaliar_lc_uc(no, 1);
        case AST_EXIT: return avaliar_exit(no);
        case AST_READLINE: return avaliar_readline(no);
        case AST_SPLIT: return avaliar_split(no);
        case AST_JOIN: return avaliar_join(no);
        case AST_SUBSTR: return avaliar_substr(no);
        case AST_INDEXOP: return avaliar_index_op(no);
        case AST_PUSH: return avaliar_push_unshift(no, 0);
        case AST_UNSHIFT: return avaliar_push_unshift(no, 1);
        case AST_POP: return avaliar_pop_shift(no, 0);
        case AST_SHIFT: return avaliar_pop_shift(no, 1);
        case AST_REVERSE: return avaliar_reverse(no);
        default:
            erro_local(ctx_linha, ctx_coluna, "expressão inválida");
            exit(EXIT_FAILURE);
    }
}

static SV* executar_bloco(NoAST* no) {
    escopo_empilhar();
    SV* ultimo = NULL;
    for (int i = 0; i < no->dados.bloco.qtd; i++) {
        if (ultimo) sv_dec(ultimo);
        ultimo = executar(no->dados.bloco.comandos[i]);
    }
    escopo_desempilhar();
    if (!ultimo) ultimo = sv_new_iv(0);
    return ultimo;
}

static SV* executar_while_loop(NoAST* no) {
    LoopCtx ctx;
    ctx.acao = ACAO_LOOP_NENHUMA;
    loop_empilhar(&ctx);

    SV* volatile ultimo = NULL;
    for (;;) {
        SV* cond = avaliar(no->dados.while_stmt.cond);
        int ok = sv_truth(cond);
        sv_dec(cond);
        if (!ok) break;
        ctx.acao = ACAO_LOOP_NENHUMA;
        if (setjmp(ctx.jmp) == 0) {
            if (ultimo) {
                sv_dec(ultimo);
                ultimo = NULL;
            }
            ultimo = executar(no->dados.while_stmt.bloco);
        } else if (ctx.acao == ACAO_LOOP_LAST) {
            break;
        }
    }

    loop_desempilhar();
    if (!ultimo) ultimo = sv_new_iv(0);
    return ultimo;
}

static SV* executar_for(NoAST* no) {
    escopo_empilhar();
    if (no->dados.for_stmt.init) {
        SV* r = executar(no->dados.for_stmt.init);
        sv_dec(r);
    }

    LoopCtx ctx;
    ctx.acao = ACAO_LOOP_NENHUMA;
    loop_empilhar(&ctx);

    SV* volatile ultimo = NULL;
    for (;;) {
        if (no->dados.for_stmt.cond) {
            SV* cond = avaliar(no->dados.for_stmt.cond);
            int ok = sv_truth(cond);
            sv_dec(cond);
            if (!ok) break;
        }
        ctx.acao = ACAO_LOOP_NENHUMA;
        if (setjmp(ctx.jmp) == 0) {
            if (ultimo) {
                sv_dec(ultimo);
                ultimo = NULL;
            }
            ultimo = executar(no->dados.for_stmt.bloco);
        } else if (ctx.acao == ACAO_LOOP_LAST) {
            break;
        }
        if (no->dados.for_stmt.passo) {
            SV* r = executar(no->dados.for_stmt.passo);
            sv_dec(r);
        }
    }

    loop_desempilhar();
    escopo_desempilhar();
    if (!ultimo) ultimo = sv_new_iv(0);
    return ultimo;
}

static SV* executar_foreach(NoAST* no) {
    SV* lista = avaliar(no->dados.foreach_stmt.lista);
    if (!(lista->flags & SV_AVOK)) {
        erro_local(ctx_linha, ctx_coluna, "foreach espera uma lista");
    }

    escopo_empilhar();
    LoopCtx ctx;
    ctx.acao = ACAO_LOOP_NENHUMA;
    loop_empilhar(&ctx);

    SV* volatile ultimo = NULL;
    for (volatile int i = 0; i < lista->u.av->qtd; i++) {
        SV* elemento = lista->u.av->elementos[i];
        if (no->dados.foreach_stmt.variavel) {
            if (no->dados.foreach_stmt.lexical)
                var_guardar_local(no->dados.foreach_stmt.variavel, elemento);
            else
                var_guardar(no->dados.foreach_stmt.variavel, elemento);
        } else {
            var_guardar("$_", elemento);
        }
        ctx.acao = ACAO_LOOP_NENHUMA;
        if (setjmp(ctx.jmp) == 0) {
            if (ultimo) {
                sv_dec(ultimo);
                ultimo = NULL;
            }
            ultimo = executar(no->dados.foreach_stmt.bloco);
        } else if (ctx.acao == ACAO_LOOP_LAST) {
            break;
        }
    }

    loop_desempilhar();
    sv_dec(lista);
    escopo_desempilhar();
    if (!ultimo) ultimo = sv_new_iv(0);
    return ultimo;
}

static SV* executar_my(NoAST* no) {
    char* nome = no->dados.atribuicao.nome;
    NoAST* expr = no->dados.atribuicao.valor;

    if (!expr) {
        SV* guardar;
        if (nome[0] == '@') guardar = sv_new_av(av_new());
        else if (nome[0] == '%') guardar = sv_new_hv(hv_new());
        else guardar = sv_new_undef();
        var_guardar_local(nome, guardar);
        sv_dec(guardar);
        return sv_new_iv(0);
    }

    SV* valor = avaliar(expr);
    SV* guardar = valor;

    if (nome[0] == '@') {
        if (valor->flags & SV_AVOK) {
            guardar = sv_copiar(valor);
        } else {
            AV* av = av_new();
            SV* item = sv_copiar(valor);
            av_push(av, item);
            sv_dec(item);
            guardar = sv_new_av(av);
        }
    } else if (nome[0] == '%') {
        if (valor->flags & SV_HVOK) {
            guardar = sv_copiar(valor);
        } else {
            HV* hv = hv_new();
            if (valor->flags & SV_AVOK) {
                AV* av = valor->u.av;
                for (int i = 0; i + 1 < av->qtd; i += 2) {
                    char* chave = sv_str(av->elementos[i]);
                    SV* item = sv_copiar(av->elementos[i + 1]);
                    hv_store(hv, chave, item);
                    sv_dec(item);
                    free(chave);
                }
            }
            guardar = sv_new_hv(hv);
        }
    } else {
        guardar = sv_copiar(valor);
    }

    var_guardar_local(nome, guardar);
    if (guardar != valor) sv_dec(guardar);
    sv_dec(valor);
    return sv_new_iv(0);
}

static SV* executar_state(NoAST* no) {
    char* nome = no->dados.state.nome;
    int id = no->dados.state.id;
    SV* persistente = estado_buscar(id);

    if (!persistente) {
        SV* inicial = avaliar(no->dados.state.valor);
        persistente = sv_copiar(inicial);
        sv_dec(inicial);
        estado_registrar(id, persistente);
    }

    var_guardar_local_com_id(nome, persistente, id);
    sv_dec(persistente);
    return sv_new_iv(0);
}

static SV* executar_atribuicao(NoAST* no) {
    SV* valor = avaliar(no->dados.atribuicao.valor);
    char* nome = no->dados.atribuicao.nome;

    if (nome) {
        marcar_ctx(no);
        SV* copia = sv_copiar(valor);
        var_guardar(nome, copia);
        sv_dec(copia);
    } else if (no->dados.atribuicao.indice) {
        SV* alvo = avaliar(no->dados.atribuicao.alvo);
        SV* indice_bruto = avaliar(no->dados.atribuicao.indice);
        SV* indice = sv_copiar(indice_bruto);
        sv_2iv(indice);
        long i = indice->u.iv;
        sv_dec(indice);
        sv_dec(indice_bruto);
        if (!(alvo->flags & SV_AVOK) || i < 0 || i >= alvo->u.av->qtd) {
            erro_local(ctx_linha, ctx_coluna, "índice fora do array");
            exit(EXIT_FAILURE);
        }
        SV* copia = sv_copiar(valor);
        sv_dec(alvo->u.av->elementos[i]);
        alvo->u.av->elementos[i] = sv_inc(copia);
        sv_dec(copia);
        sv_dec(alvo);
    } else if (no->dados.atribuicao.chave) {
        SV* alvo = avaliar(no->dados.atribuicao.alvo);
        SV* chave = avaliar(no->dados.atribuicao.chave);
        char* texto = sv_str(chave);
        if (!(alvo->flags & SV_HVOK)) {
            erro_local(ctx_linha, ctx_coluna, "alvo não é um hash");
            exit(EXIT_FAILURE);
        }
        SV* copia = sv_copiar(valor);
        hv_store(alvo->u.hv, texto, copia);
        sv_dec(copia);
        free(texto);
        sv_dec(chave);
        sv_dec(alvo);
    }

    SV* resultado = sv_inc(valor);
    sv_dec(valor);
    return resultado;
}

static SV* executar(NoAST* no) {
    marcar_ctx(no);
    switch (no->tipo) {
        case AST_MY: return executar_my(no);
        case AST_STATE: return executar_state(no);
        case AST_ATRIBUICAO: return executar_atribuicao(no);
        case AST_BLOCO: return executar_bloco(no);
        case AST_SUB:
            sub_registrar(no->dados.sub.nome, no->dados.sub.bloco);
            return sv_new_iv(0);
        case AST_RETURN:
            fazer_return(no);
            return NULL;
        case AST_LAST:
            fazer_controle_loop(no, ACAO_LOOP_LAST);
            return NULL;
        case AST_NEXT:
            fazer_controle_loop(no, ACAO_LOOP_NEXT);
            return NULL;
        case AST_PRINT: {
            SV* valor = avaliar(no->dados.print_stmt.expr);
            char* texto = sv_str(valor);
            fputs(texto, stdout);
            free(texto);
            sv_dec(valor);
            return sv_new_iv(0);
        }
        case AST_SAY: {
            SV* valor = avaliar(no->dados.print_stmt.expr);
            char* texto = sv_str(valor);
            printf("%s\n", texto);
            free(texto);
            sv_dec(valor);
            return sv_new_iv(0);
        }
        case AST_IF: {
            SV* cond = avaliar(no->dados.if_stmt.cond);
            int ok = sv_truth(cond);
            sv_dec(cond);
            if (ok) return executar(no->dados.if_stmt.bloco);
            if (no->dados.if_stmt.senao)
                return executar(no->dados.if_stmt.senao);
            return sv_new_iv(0);
        }
        case AST_WHILE: return executar_while_loop(no);
        case AST_FOR: return executar_for(no);
        case AST_FOREACH: return executar_foreach(no);
        default:
            return avaliar(no);
    }
}

static int termina_com(const char* texto, const char* sufixo) {
    size_t nt = strlen(texto);
    size_t ns = strlen(sufixo);
    return nt >= ns && strcmp(texto + nt - ns, sufixo) == 0;
}

static void ignorar_shebang(void) {
    if (strncmp(codigo_fonte, "#!", 2) != 0) return;

    char* fim = strchr(codigo_fonte, '\n');
    size_t comprimento = fim ? (size_t)(fim - codigo_fonte) : strlen(codigo_fonte);
    char* linha = malloc(comprimento + 1);
    memcpy(linha, codigo_fonte, comprimento);
    linha[comprimento] = '\0';

    size_t util = comprimento;
    while (util > 0 && isspace((unsigned char)linha[util - 1]))
        linha[--util] = '\0';

    int reconhecido = termina_com(linha, "/perl") ||
                      termina_com(linha, "/minidrom") ||
                      termina_com(linha, " perl") ||
                      termina_com(linha, " minidrom");
    if (reconhecido) memset(codigo_fonte, ' ', comprimento);
    free(linha);
}

static void mostrar_banner_interativo(void) {
    printf("minidrom %s (main, %s %s) [%s] on %s\n",
           MINIDROM_VERSION, __DATE__, __TIME__, MINIDROM_COMPILER, MINIDROM_PLATFORM);
    printf("Digite Ctrl-D para encerrar. Use -h/--help para ajuda.\n");
    fflush(stdout);
}

static void mostrar_uso(const char* programa) {
    printf("Uso: %s [opção] [arquivo]\n", programa);
    printf("Interpretador Minidrom.\n\n");
    printf("Opções:\n");
    printf("  -c             Verifica a sintaxe e sai\n");
    printf("  -e CÓDIGO      Executa código inline\n");
    printf("  -n             Executa o programa uma vez para cada linha de entrada\n");
    printf("  -p             Como -n, imprimindo $_ ao final de cada iteração\n");
    printf("  -j N           Trabalhos paralelos em -n/-p (padrão: 1)\n");
    printf("  -h, --help     Mostra esta ajuda e sai\n");
    printf("  -v, --version  Mostra a versão e sai\n");
    printf("\nSem arquivo, lê o código da entrada padrão (banner apenas em terminal interativo).\n");
}

int main(int argc, char** argv) {
    FILE* fonte = stdin;
    int checar_sintaxe = 0;
    int loop_implicito = 0;
    int imprimir_filtro = 0;
    int jobs = 1;
    int codigo_saida = 0;
    const char* nome_arquivo = NULL;
    char* codigo_inline = NULL;
    char** args_programa = NULL;
    int qtd_args_programa = 0;
    int fim_opcoes = 0;

    for (int i = 1; i < argc; i++) {
        if (nome_arquivo || fim_opcoes) {
            args_programa = realloc(args_programa,
                                     (qtd_args_programa + 1) * sizeof(char*));
            args_programa[qtd_args_programa++] = argv[i];
            continue;
        }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            mostrar_uso(argv[0]);
            return EXIT_SUCCESS;
        }
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
            printf("minidrom %s\n", MINIDROM_VERSION);
            return EXIT_SUCCESS;
        }
        if (strcmp(argv[i], "-c") == 0) {
            checar_sintaxe = 1;
            continue;
        }
        if (strcmp(argv[i], "-n") == 0) {
            loop_implicito = 1;
            continue;
        }
        if (strcmp(argv[i], "-p") == 0) {
            loop_implicito = 1;
            imprimir_filtro = 1;
            continue;
        }
        if (strcmp(argv[i], "-j") == 0 || strcmp(argv[i], "--jobs") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "minidrom: faltando número após -j\n");
                return EXIT_FAILURE;
            }
            jobs = atoi(argv[++i]);
            if (jobs < 1) {
                fprintf(stderr, "minidrom: -j precisa de um número >= 1\n");
                return EXIT_FAILURE;
            }
            continue;
        }
        if (strncmp(argv[i], "--jobs=", 7) == 0) {
            jobs = atoi(argv[i] + 7);
            if (jobs < 1) {
                fprintf(stderr, "minidrom: --jobs precisa de um número >= 1\n");
                return EXIT_FAILURE;
            }
            continue;
        }
        if (strncmp(argv[i], "-j", 2) == 0 && argv[i][2] != '\0') {
            jobs = atoi(argv[i] + 2);
            if (jobs < 1) {
                fprintf(stderr, "minidrom: -j precisa de um número >= 1\n");
                return EXIT_FAILURE;
            }
            continue;
        }
        if (strcmp(argv[i], "-e") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "minidrom: faltando código após -e\n");
                return EXIT_FAILURE;
            }
            if (nome_arquivo) {
                fprintf(stderr, "minidrom: -e não pode ser combinado com arquivo\n");
                return EXIT_FAILURE;
            }
            char* trecho = argv[++i];
            if (codigo_inline) {
                size_t atual = strlen(codigo_inline);
                size_t novo_tamanho = atual + strlen(trecho) + 2;
                codigo_inline = realloc(codigo_inline, novo_tamanho);
                codigo_inline[atual] = '\n';
                strcpy(codigo_inline + atual + 1, trecho);
            } else {
                codigo_inline = strdup(trecho);
            }
            continue;
        }
        if (strcmp(argv[i], "--") == 0) {
            if (codigo_inline) {
                fim_opcoes = 1;
                continue;
            }
            if (i + 1 >= argc) {
                fprintf(stderr, "minidrom: faltando arquivo após --\n");
                return EXIT_FAILURE;
            }
            if (nome_arquivo) {
                fprintf(stderr, "minidrom: arquivo extra: %s\n", argv[i + 1]);
                return EXIT_FAILURE;
            }
            nome_arquivo = argv[++i];
            continue;
        }
        if (argv[i][0] == '-') {
            fprintf(stderr, "minidrom: opção desconhecida: %s\n", argv[i]);
            fprintf(stderr, "Use --help para ver as opções.\n");
            return EXIT_FAILURE;
        }
        if (codigo_inline) {
            fim_opcoes = 1;
            args_programa = realloc(args_programa,
                                     (qtd_args_programa + 1) * sizeof(char*));
            args_programa[qtd_args_programa++] = argv[i];
            continue;
        }
        nome_arquivo = argv[i];
    }

    if (jobs > 64) {
        fprintf(stderr, "minidrom: -j aceita no máximo 64 trabalhadores\n");
        return EXIT_FAILURE;
    }

    const char* rotulo = nome_arquivo ? nome_arquivo : (codigo_inline ? "-e" : "-");

    if (!nome_arquivo && !codigo_inline && !checar_sintaxe && isatty(fileno(stdin)))
        mostrar_banner_interativo();

    if (nome_arquivo) {
        fonte = fopen(nome_arquivo, "r");
        if (!fonte) {
            perror(nome_arquivo);
            return EXIT_FAILURE;
        }
    }

    size_t len = 0;
    if (codigo_inline) {
        len = strlen(codigo_inline);
        codigo_fonte = malloc(len + 1);
        memcpy(codigo_fonte, codigo_inline, len + 1);
        free(codigo_inline);
    } else {
        size_t cap = 4096;
        codigo_fonte = malloc(cap);
        int ch;
        while ((ch = fgetc(fonte)) != EOF) {
            if (len + 1 >= cap) {
                cap *= 2;
                codigo_fonte = realloc(codigo_fonte, cap);
            }
            codigo_fonte[len++] = (char)ch;
        }
        codigo_fonte[len] = '\0';
        if (fonte != stdin) fclose(fonte);
    }

    ignorar_shebang();

    posicao = 0;
    token_inicio = 0;
    escopo_empilhar();
    SV* under = sv_new_pv("");
    var_guardar_local("$_", under);
    sv_dec(under);
    for (int i = 1; i <= 9; i++) {
        char nome_cap[3] = {'$', (char)('0' + i), '\0'};
        SV* undef_cap = sv_new_undef();
        var_guardar_local(nome_cap, undef_cap);
        sv_dec(undef_cap);
    }
    {
        SV* undef_ab = sv_new_undef();
        var_guardar_local("$a", undef_ab);
        var_guardar_local("$b", undef_ab);
        sv_dec(undef_ab);
    }

    {
        AV* argv_av = av_new();
        for (int i = 0; i < qtd_args_programa; i++) {
            SV* arg = sv_new_pv(args_programa[i]);
            av_push(argv_av, arg);
            sv_dec(arg);
        }
        SV* argv_sv = sv_new_av(argv_av);
        var_guardar_local("@ARGV", argv_sv);
        sv_dec(argv_sv);
    }
    readline_argv = args_programa;
    readline_qtd = qtd_args_programa;
    readline_idx = 0;
    readline_fh = NULL;

    avancar();
    if (checar_sintaxe) {
        while (token_atual.tipo != TOK_EOF) {
            NoAST* comando = parse_comando();
            libera_no(comando, 0);
        }
        printf("%s syntax OK\n", rotulo);
    } else if (loop_implicito) {
        NoAST** comandos = NULL;
        int qtd = 0;
        while (token_atual.tipo != TOK_EOF) {
            comandos = realloc(comandos, (qtd + 1) * sizeof(NoAST*));
            comandos[qtd++] = parse_comando();
        }
        NoAST* bloco = criar_no_bloco(comandos, qtd);
        int paralelo_seguro = jobs > 1 && qtd_args_programa > 0 &&
                              !contem_no_tipo(bloco, AST_STATE, AST_READLINE, AST_EXIT);
        SV* resultado = paralelo_seguro
                             ? executar_modo_filtro_paralelo(bloco, imprimir_filtro, jobs)
                             : executar_modo_filtro(bloco, imprimir_filtro);
        if (paralelo_seguro) {
            sv_2iv(resultado);
            codigo_saida = (int)resultado->u.iv;
        }
        sv_dec(resultado);
        libera_no(bloco, 1);
    } else {
        while (token_atual.tipo != TOK_EOF) {
            NoAST* comando = parse_comando();
            SV* resultado = executar(comando);
            sv_dec(resultado);
            libera_no(comando, 1);
        }
    }

    free(token_atual.valor);
    for (int i = 0; i < qtd_subs; i++) {
        free(subs[i].nome);
        libera_no(subs[i].bloco, 0);
    }
    while (qtd_escopos > 0) escopo_desempilhar();
    estados_libera();
    if (readline_fh) fclose(readline_fh);
    free(args_programa);
    free(codigo_fonte);
    free(escopos);
    free(subs);
    free(pilha_retorno);
    free(pilha_loop);
    free(buffer_lex.dados);
    return codigo_saida ? codigo_saida : EXIT_SUCCESS;
}

