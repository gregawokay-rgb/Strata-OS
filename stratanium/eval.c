#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef enum {
    TOK_EOF = 0, TOK_IDENT, TOK_INT, TOK_STR,
    TOK_KW_FN, TOK_KW_STRUCT, TOK_KW_ENUM, TOK_KW_CONST, TOK_KW_IMPORT, TOK_KW_LET, TOK_KW_AS,
    TOK_KW_IF, TOK_KW_ELSE, TOK_KW_WHILE, TOK_KW_FOR, TOK_KW_IN,
    TOK_KW_SWITCH, TOK_KW_CASE, TOK_KW_DEFAULT,
    TOK_KW_BREAK, TOK_KW_CONTINUE,
    TOK_KW_RETURN, TOK_KW_PRINT, TOK_KW_SIZEOF, TOK_KW_TRUE, TOK_KW_FALSE,
    TOK_ARROW, TOK_DOTDOT, TOK_COLON, TOK_DOT, TOK_SEMI, TOK_COMMA,
    TOK_LPAREN, TOK_RPAREN, TOK_LBRACE, TOK_RBRACE, TOK_LBRACKET, TOK_RBRACKET,
    TOK_ASSIGN, TOK_PLUSEQ, TOK_MINUSEQ, TOK_STAREQ, TOK_SLASHEQ, TOK_PERCENTEQ,
    TOK_BITANDEQ, TOK_BITOREQ, TOK_BITXOREQ,
    TOK_EQ, TOK_NEQ, TOK_LT, TOK_GT, TOK_LE, TOK_GE,
    TOK_SHL, TOK_SHR,
    TOK_AND, TOK_OR, TOK_BANG,
    TOK_BITAND, TOK_BITOR, TOK_BITXOR, TOK_TILDE,
    TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_PERCENT
} TokenKind;

typedef struct { TokenKind kind; char *lexeme; int line; } Token;
typedef struct { const char *src; size_t pos; int line; } Lexer;

static char *xstrdup_n(const char *s, size_t n) {
    char *p = (char *)malloc(n + 1);
    if (!p) exit(1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static char *unquote_str(const char *raw) {
    size_t len = strlen(raw);
    if (len >= 2 && raw[0] == '"' && raw[len - 1] == '"') {
        char *out = (char *)malloc(len);
        if (!out) exit(1);
        size_t j = 0;
        for (size_t i = 1; i + 1 < len; i++) {
            if (raw[i] == '\\' && i + 2 < len) {
                i++;
                if (raw[i] == 'n') out[j++] = '\n';
                else if (raw[i] == 't') out[j++] = '\t';
                else out[j++] = raw[i];
            } else {
                out[j++] = raw[i];
            }
        }
        out[j] = '\0';
        return out;
    }
    return xstrdup_n(raw, len);
}

static Token make_token(TokenKind kind, const char *start, size_t len, int line) {
    Token t = { .kind = kind, .lexeme = xstrdup_n(start, len), .line = line };
    return t;
}

static TokenKind ident_kind(const char *s, size_t len) {
    struct { const char *kw; TokenKind kind; } kws[] = {
        {"fn", TOK_KW_FN}, {"struct", TOK_KW_STRUCT}, {"enum", TOK_KW_ENUM},
        {"const", TOK_KW_CONST}, {"import", TOK_KW_IMPORT}, {"let", TOK_KW_LET},
        {"as", TOK_KW_AS},
        {"if", TOK_KW_IF}, {"else", TOK_KW_ELSE},
        {"while", TOK_KW_WHILE}, {"for", TOK_KW_FOR}, {"in", TOK_KW_IN},
        {"switch", TOK_KW_SWITCH}, {"case", TOK_KW_CASE}, {"default", TOK_KW_DEFAULT},
        {"break", TOK_KW_BREAK}, {"continue", TOK_KW_CONTINUE},
        {"return", TOK_KW_RETURN}, {"print", TOK_KW_PRINT}, {"sizeof", TOK_KW_SIZEOF},
        {"true", TOK_KW_TRUE}, {"false", TOK_KW_FALSE},
    };
    for (size_t i = 0; i < sizeof(kws) / sizeof(kws[0]); i++) {
        if (strlen(kws[i].kw) == len && memcmp(kws[i].kw, s, len) == 0) return kws[i].kind;
    }
    return TOK_IDENT;
}

static void skip_ws_and_comments(Lexer *l) {
    for (;;) {
        while (l->src[l->pos] != '\0' && isspace((unsigned char)l->src[l->pos])) {
            if (l->src[l->pos] == '\n') l->line++;
            l->pos++;
        }
        if (l->src[l->pos] == '/' && l->src[l->pos + 1] == '/') {
            l->pos += 2;
            while (l->src[l->pos] != '\0' && l->src[l->pos] != '\n') l->pos++;
            continue;
        }
        break;
    }
}

static int is_hex_digit(char c) {
    return isdigit((unsigned char)c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static int is_bin_digit(char c) {
    return c == '0' || c == '1';
}

static Token next_token(Lexer *l) {
    skip_ws_and_comments(l);
    const char *cur = l->src + l->pos;
    int line = l->line;
    if (*cur == '\0') return make_token(TOK_EOF, "", 0, line);
    if (isalpha((unsigned char)*cur) || *cur == '_') {
        size_t len = 1;
        while (isalnum((unsigned char)cur[len]) || cur[len] == '_') len++;
        l->pos += len;
        return make_token(ident_kind(cur, len), cur, len, line);
    }
    if (isdigit((unsigned char)*cur)) {
        size_t len = 1;
        if (cur[0] == '0' && (cur[1] == 'x' || cur[1] == 'X')) {
            len = 2;
            while (is_hex_digit(cur[len])) len++;
        } else if (cur[0] == '0' && (cur[1] == 'b' || cur[1] == 'B')) {
            len = 2;
            while (is_bin_digit(cur[len])) len++;
        } else {
            while (isdigit((unsigned char)cur[len])) len++;
        }
        l->pos += len;
        return make_token(TOK_INT, cur, len, line);
    }
    if (*cur == '"') {
        size_t len = 1;
        while (cur[len] != '\0' && cur[len] != '"') {
            if (cur[len] == '\n') l->line++;
            if (cur[len] == '\\' && cur[len + 1] != '\0') len++;
            len++;
        }
        if (cur[len] == '"') len++;
        l->pos += len;
        return make_token(TOK_STR, cur, len, line);
    }
    if (cur[0] == '-' && cur[1] == '>') { l->pos += 2; return make_token(TOK_ARROW, "->", 2, line); }
    if (cur[0] == '.' && cur[1] == '.') { l->pos += 2; return make_token(TOK_DOTDOT, "..", 2, line); }
    if (cur[0] == '+' && cur[1] == '=') { l->pos += 2; return make_token(TOK_PLUSEQ, "+=", 2, line); }
    if (cur[0] == '-' && cur[1] == '=') { l->pos += 2; return make_token(TOK_MINUSEQ, "-=", 2, line); }
    if (cur[0] == '*' && cur[1] == '=') { l->pos += 2; return make_token(TOK_STAREQ, "*=", 2, line); }
    if (cur[0] == '/' && cur[1] == '=') { l->pos += 2; return make_token(TOK_SLASHEQ, "/=", 2, line); }
    if (cur[0] == '%' && cur[1] == '=') { l->pos += 2; return make_token(TOK_PERCENTEQ, "%=", 2, line); }
    if (cur[0] == '&' && cur[1] == '=') { l->pos += 2; return make_token(TOK_BITANDEQ, "&=", 2, line); }
    if (cur[0] == '|' && cur[1] == '=') { l->pos += 2; return make_token(TOK_BITOREQ, "|=", 2, line); }
    if (cur[0] == '^' && cur[1] == '=') { l->pos += 2; return make_token(TOK_BITXOREQ, "^=", 2, line); }
    if (cur[0] == '=' && cur[1] == '=') { l->pos += 2; return make_token(TOK_EQ, "==", 2, line); }
    if (cur[0] == '!' && cur[1] == '=') { l->pos += 2; return make_token(TOK_NEQ, "!=", 2, line); }
    if (cur[0] == '<' && cur[1] == '<') { l->pos += 2; return make_token(TOK_SHL, "<<", 2, line); }
    if (cur[0] == '>' && cur[1] == '>') { l->pos += 2; return make_token(TOK_SHR, ">>", 2, line); }
    if (cur[0] == '<' && cur[1] == '=') { l->pos += 2; return make_token(TOK_LE, "<=", 2, line); }
    if (cur[0] == '>' && cur[1] == '=') { l->pos += 2; return make_token(TOK_GE, ">=", 2, line); }
    if (cur[0] == '&' && cur[1] == '&') { l->pos += 2; return make_token(TOK_AND, "&&", 2, line); }
    if (cur[0] == '|' && cur[1] == '|') { l->pos += 2; return make_token(TOK_OR, "||", 2, line); }
    l->pos += 1;
    switch (*cur) {
        case ':': return make_token(TOK_COLON, ":", 1, line);
        case '.': return make_token(TOK_DOT, ".", 1, line);
        case ';': return make_token(TOK_SEMI, ";", 1, line);
        case ',': return make_token(TOK_COMMA, ",", 1, line);
        case '(': return make_token(TOK_LPAREN, "(", 1, line);
        case ')': return make_token(TOK_RPAREN, ")", 1, line);
        case '{': return make_token(TOK_LBRACE, "{", 1, line);
        case '}': return make_token(TOK_RBRACE, "}", 1, line);
        case '[': return make_token(TOK_LBRACKET, "[", 1, line);
        case ']': return make_token(TOK_RBRACKET, "]", 1, line);
        case '=': return make_token(TOK_ASSIGN, "=", 1, line);
        case '!': return make_token(TOK_BANG, "!", 1, line);
        case '~': return make_token(TOK_TILDE, "~", 1, line);
        case '&': return make_token(TOK_BITAND, "&", 1, line);
        case '|': return make_token(TOK_BITOR, "|", 1, line);
        case '^': return make_token(TOK_BITXOR, "^", 1, line);
        case '<': return make_token(TOK_LT, "<", 1, line);
        case '>': return make_token(TOK_GT, ">", 1, line);
        case '+': return make_token(TOK_PLUS, "+", 1, line);
        case '-': return make_token(TOK_MINUS, "-", 1, line);
        case '*': return make_token(TOK_STAR, "*", 1, line);
        case '/': return make_token(TOK_SLASH, "/", 1, line);
        case '%': return make_token(TOK_PERCENT, "%", 1, line);
        default:  return make_token(TOK_IDENT, cur, 1, line);
    }
}

static long parse_int_literal(const char *s) {
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return strtol(s + 2, NULL, 16);
    if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) return strtol(s + 2, NULL, 2);
    return strtol(s, NULL, 10);
}

#define MAX_PARAMS 16
#define MAX_ARGS 16
#define MAX_ELEMS 64
#define MAX_FIELDS 24
#define MAX_ENUM_VARIANTS 32
#define MAX_STRUCTS 64
#define MAX_ENUMS 64
#define MAX_CONSTS 64
#define MAX_FNS 128
#define MAX_CASES 32
#define MAX_IMPORTS 32

typedef enum {
    TY_I8, TY_I16, TY_I32, TY_I64,
    TY_U8, TY_U16, TY_U32, TY_U64, TY_USIZE,
    TY_BOOL, TY_STR, TY_ARRAY, TY_STRUCT, TY_PTR, TY_VOID
} TypeKind;

typedef struct TypeInfo TypeInfo;
struct TypeInfo {
    TypeKind kind;
    TypeKind elem;
    char struct_name[64];
    TypeInfo *elem_type;
    TypeInfo *pointee;
};

static int is_int_type(TypeKind k) {
    return k == TY_I8 || k == TY_I16 || k == TY_I32 || k == TY_I64 ||
           k == TY_U8 || k == TY_U16 || k == TY_U32 || k == TY_U64 || k == TY_USIZE;
}

typedef struct { char *name; TypeInfo type; } StructField;
typedef struct { char *name; StructField fields[MAX_FIELDS]; int field_count; } StructDecl;
typedef struct { char *name; long value; } EnumVariant;
typedef struct { char *name; EnumVariant variants[MAX_ENUM_VARIANTS]; int variant_count; } EnumDecl;

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef struct {
    char *name;
    TypeInfo type;
    int has_type;
    Expr *expr;
    int line;
} ConstDecl;

typedef struct {
    Expr *match_expr;
    Stmt *body;
} SwitchCase;

typedef enum {
    EXPR_INT, EXPR_BOOL, EXPR_STR, EXPR_VAR,
    EXPR_ARRAY_LIT, EXPR_INDEX, EXPR_STRUCT_LIT, EXPR_FIELD,
    EXPR_CAST,
    EXPR_SIZEOF_TYPE, EXPR_SIZEOF_EXPR,
    EXPR_UNARY, EXPR_BINARY, EXPR_CALL, EXPR_METHOD_CALL
} ExprKind;

struct Expr {
    ExprKind kind;
    int line;
    char *text;
    char *field;
    char op[4];
    TypeInfo sizeof_type;
    TypeInfo cast_type;
    Expr *left;
    Expr *right;
    Expr *args[MAX_ARGS];
    int arg_count;
    Expr *elems[MAX_ELEMS];
    int elem_count;
    char *field_names[MAX_FIELDS];
    Expr *field_vals[MAX_FIELDS];
    int init_field_count;
};

typedef enum {
    STMT_LET, STMT_LVAL_ASSIGN,
    STMT_IF, STMT_WHILE, STMT_FOR_RANGE, STMT_FOR_EACH, STMT_SWITCH,
    STMT_BREAK, STMT_CONTINUE, STMT_RETURN, STMT_PRINT, STMT_EXPR
} StmtKind;

struct Stmt {
    StmtKind kind;
    int line;
    char *name;
    char op[4];
    TypeInfo declared_type;
    int has_declared_type;
    Expr *expr;
    Expr *range_end;
    Expr *rhs_expr;
    Stmt *then_block;
    Stmt *else_block;
    SwitchCase cases[MAX_CASES];
    int case_count;
    Stmt *default_block;
    Stmt *next;
};

typedef struct {
    char *name;
    char owner_struct[64];
    int is_method;
    char *params[MAX_PARAMS];
    TypeInfo param_types[MAX_PARAMS];
    int param_count;
    TypeInfo ret_type;
    Stmt *body;
} FnDecl;

typedef struct {
    StructDecl structs[MAX_STRUCTS];
    int struct_count;
    EnumDecl enums[MAX_ENUMS];
    int enum_count;
    ConstDecl consts[MAX_CONSTS];
    int const_count;
    FnDecl fns[MAX_FNS];
    int fn_count;
    char *imported[MAX_IMPORTS];
    int import_count;
} Program;

static long sizeof_type_info_prog(const Program *prog, TypeInfo t, int line);

static TypeInfo make_type(TypeKind k, TypeKind elem, const char *sname) {
    TypeInfo t = { .kind = k, .elem = elem, .elem_type = NULL, .pointee = NULL };
    t.struct_name[0] = '\0';
    if (sname) snprintf(t.struct_name, sizeof(t.struct_name), "%s", sname);
    return t;
}

static TypeInfo make_array_type_info(TypeInfo elem_t) {
    TypeInfo *heap_t = (TypeInfo *)malloc(sizeof(TypeInfo));
    if (!heap_t) exit(1);
    *heap_t = elem_t;
    TypeInfo t = { .kind = TY_ARRAY, .elem = elem_t.kind, .elem_type = heap_t, .pointee = NULL };
    t.struct_name[0] = '\0';
    return t;
}

static TypeInfo array_elem_type_info(TypeInfo arr_t) {
    if (arr_t.elem_type) return *arr_t.elem_type;
    if (arr_t.elem == TY_STRUCT) return make_type(TY_STRUCT, TY_VOID, arr_t.struct_name);
    return make_type(arr_t.elem, TY_VOID, NULL);
}

static TypeInfo make_ptr_type(TypeInfo target) {
    TypeInfo *heap_t = (TypeInfo *)malloc(sizeof(TypeInfo));
    if (!heap_t) exit(1);
    *heap_t = target;
    TypeInfo t = { .kind = TY_PTR, .elem = TY_VOID, .elem_type = NULL, .pointee = heap_t };
    t.struct_name[0] = '\0';
    return t;
}

static int type_eq(TypeInfo a, TypeInfo b) {
    if (is_int_type(a.kind) && is_int_type(b.kind)) return 1;
    if (a.kind != b.kind) return 0;
    if (a.kind == TY_ARRAY) return type_eq(array_elem_type_info(a), array_elem_type_info(b));
    if (a.kind == TY_STRUCT) return strcmp(a.struct_name, b.struct_name) == 0;
    if (a.kind == TY_PTR) {
        if (!a.pointee || !b.pointee) return 0;
        return type_eq(*a.pointee, *b.pointee);
    }
    return 1;
}

static const char *type_info_str(TypeInfo t) {
    static char buf[128];
    if (t.kind == TY_PTR) {
        const char *inner = t.pointee ? type_info_str(*t.pointee) : "void";
        snprintf(buf, sizeof(buf), "*%s", inner);
        return buf;
    }
    if (t.kind == TY_ARRAY) {
        const char *inner = type_info_str(array_elem_type_info(t));
        snprintf(buf, sizeof(buf), "[%s]", inner);
        return buf;
    }
    if (t.kind == TY_STRUCT) return t.struct_name[0] ? t.struct_name : "struct";
    switch (t.kind) {
        case TY_I8:    return "i8";
        case TY_I16:   return "i16";
        case TY_I32:   return "i32";
        case TY_I64:   return "i64";
        case TY_U8:    return "u8";
        case TY_U16:   return "u16";
        case TY_U32:   return "u32";
        case TY_U64:   return "u64";
        case TY_USIZE: return "usize";
        case TY_BOOL:  return "bool";
        case TY_STR:   return "str";
        case TY_VOID:  return "void";
        default:       return "unknown";
    }
}

typedef struct { Lexer lex; Token cur; } Parser;

static void advance(Parser *p) { free(p->cur.lexeme); p->cur = next_token(&p->lex); }
static int match(Parser *p, TokenKind k) { if (p->cur.kind == k) { advance(p); return 1; } return 0; }
static void expect(Parser *p, TokenKind k, const char *msg) {
    if (p->cur.kind != k) {
        fprintf(stderr, "parse error line %d: expected %s, got '%s'\n", p->cur.line, msg, p->cur.lexeme);
        exit(1);
    }
    advance(p);
}

static int is_assign_tok(TokenKind k, char out_op[4]) {
    switch (k) {
        case TOK_ASSIGN:    snprintf(out_op, 4, "=");  return 1;
        case TOK_PLUSEQ:    snprintf(out_op, 4, "+");  return 1;
        case TOK_MINUSEQ:   snprintf(out_op, 4, "-");  return 1;
        case TOK_STAREQ:    snprintf(out_op, 4, "*");  return 1;
        case TOK_SLASHEQ:   snprintf(out_op, 4, "/");  return 1;
        case TOK_PERCENTEQ: snprintf(out_op, 4, "%%"); return 1;
        case TOK_BITANDEQ:  snprintf(out_op, 4, "&");  return 1;
        case TOK_BITOREQ:   snprintf(out_op, 4, "|");  return 1;
        case TOK_BITXOREQ:  snprintf(out_op, 4, "^");  return 1;
        default: return 0;
    }
}

static TypeInfo parse_type_info(Parser *p) {
    if (match(p, TOK_STAR)) {
        TypeInfo target = parse_type_info(p);
        return make_ptr_type(target);
    }
    if (match(p, TOK_LBRACKET)) {
        TypeInfo inner = parse_type_info(p);
        if (match(p, TOK_SEMI)) {
            if (p->cur.kind == TOK_INT) advance(p);
        }
        expect(p, TOK_RBRACKET, "']'");
        return make_array_type_info(inner);
    }
    const char *name = p->cur.lexeme;
    TypeInfo ti = make_type(TY_VOID, TY_VOID, NULL);
    if (strcmp(name, "void") == 0 || strcmp(name, "U0") == 0) ti = make_type(TY_VOID, TY_VOID, NULL);
    else if (strcmp(name, "i8") == 0) ti = make_type(TY_I8, TY_VOID, NULL);
    else if (strcmp(name, "i16") == 0) ti = make_type(TY_I16, TY_VOID, NULL);
    else if (strcmp(name, "i32") == 0 || strcmp(name, "int") == 0) ti = make_type(TY_I32, TY_VOID, NULL);
    else if (strcmp(name, "i64") == 0 || strcmp(name, "I64") == 0) ti = make_type(TY_I64, TY_VOID, NULL);
    else if (strcmp(name, "u8") == 0) ti = make_type(TY_U8, TY_VOID, NULL);
    else if (strcmp(name, "u16") == 0) ti = make_type(TY_U16, TY_VOID, NULL);
    else if (strcmp(name, "u32") == 0) ti = make_type(TY_U32, TY_VOID, NULL);
    else if (strcmp(name, "u64") == 0 || strcmp(name, "U64") == 0) ti = make_type(TY_U64, TY_VOID, NULL);
    else if (strcmp(name, "usize") == 0) ti = make_type(TY_USIZE, TY_VOID, NULL);
    else if (strcmp(name, "bool") == 0) ti = make_type(TY_BOOL, TY_VOID, NULL);
    else if (strcmp(name, "str") == 0) ti = make_type(TY_STR, TY_VOID, NULL);
    else if (p->cur.kind == TOK_IDENT) ti = make_type(TY_STRUCT, TY_VOID, name);
    else {
        fprintf(stderr, "type error line %d: unknown type '%s'\n", p->cur.line, name);
        exit(1);
    }
    advance(p);
    return ti;
}

static Expr *new_expr(ExprKind k, int line) {
    Expr *e = (Expr *)calloc(1, sizeof(Expr));
    if (!e) exit(1);
    e->kind = k;
    e->line = line;
    return e;
}

static Stmt *new_stmt(StmtKind k, int line) {
    Stmt *s = (Stmt *)calloc(1, sizeof(Stmt));
    if (!s) exit(1);
    s->kind = k;
    s->line = line;
    return s;
}

static Expr *parse_expr(Parser *p);

static Expr *parse_postfix(Parser *p, Expr *base) {
    for (;;) {
        int line = p->cur.line;
        if (match(p, TOK_LBRACKET)) {
            Expr *idx = new_expr(EXPR_INDEX, line);
            idx->left = base;
            idx->right = parse_expr(p);
            expect(p, TOK_RBRACKET, "']'");
            base = idx;
        } else if (match(p, TOK_DOT)) {
            if (p->cur.kind != TOK_IDENT) {
                fprintf(stderr, "parse error line %d: expected member name after '.'\n", p->cur.line);
                exit(1);
            }
            char *mname = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
            advance(p);
            if (match(p, TOK_LPAREN)) {
                Expr *mc = new_expr(EXPR_METHOD_CALL, line);
                mc->left = base;
                mc->field = mname;
                if (p->cur.kind != TOK_RPAREN) {
                    for (;;) {
                        if (mc->arg_count >= MAX_ARGS) {
                            fprintf(stderr, "parse error line %d: too many arguments\n", p->cur.line);
                            exit(1);
                        }
                        mc->args[mc->arg_count++] = parse_expr(p);
                        if (!match(p, TOK_COMMA)) break;
                    }
                }
                expect(p, TOK_RPAREN, "')'");
                base = mc;
            } else {
                Expr *fld = new_expr(EXPR_FIELD, line);
                fld->left = base;
                fld->field = mname;
                base = fld;
            }
        } else {
            break;
        }
    }
    return base;
}

static int looks_like_type_start(const Parser *p) {
    if (p->cur.kind == TOK_STAR || p->cur.kind == TOK_LBRACKET) return 1;
    if (p->cur.kind == TOK_IDENT) {
        const char *s = p->cur.lexeme;
        if (strcmp(s, "i8") == 0 || strcmp(s, "i16") == 0 || strcmp(s, "i32") == 0 || strcmp(s, "i64") == 0 ||
            strcmp(s, "u8") == 0 || strcmp(s, "u16") == 0 || strcmp(s, "u32") == 0 || strcmp(s, "u64") == 0 ||
            strcmp(s, "usize") == 0 || strcmp(s, "bool") == 0 || strcmp(s, "str") == 0 || strcmp(s, "void") == 0 ||
            strcmp(s, "int") == 0 || strcmp(s, "I64") == 0 || strcmp(s, "U64") == 0 || strcmp(s, "U0") == 0 ||
            isupper((unsigned char)s[0])) {
            return 1;
        }
    }
    return 0;
}

static Expr *parse_primary(Parser *p) {
    int line = p->cur.line;
    if (match(p, TOK_KW_SIZEOF)) {
        expect(p, TOK_LPAREN, "'('");
        if (looks_like_type_start(p)) {
            TypeInfo ti = parse_type_info(p);
            expect(p, TOK_RPAREN, "')'");
            Expr *se = new_expr(EXPR_SIZEOF_TYPE, line);
            se->sizeof_type = ti;
            return parse_postfix(p, se);
        }
        Expr *inner = parse_expr(p);
        expect(p, TOK_RPAREN, "')'");
        Expr *se = new_expr(EXPR_SIZEOF_EXPR, line);
        se->left = inner;
        return parse_postfix(p, se);
    }
    if (match(p, TOK_LBRACKET)) {
        Expr *arr = new_expr(EXPR_ARRAY_LIT, line);
        if (p->cur.kind != TOK_RBRACKET) {
            for (;;) {
                if (arr->elem_count >= MAX_ELEMS) {
                    fprintf(stderr, "parse error line %d: too many array elements\n", p->cur.line);
                    exit(1);
                }
                arr->elems[arr->elem_count++] = parse_expr(p);
                if (!match(p, TOK_COMMA)) break;
            }
        }
        expect(p, TOK_RBRACKET, "']'");
        return parse_postfix(p, arr);
    }
    if (p->cur.kind == TOK_INT || p->cur.kind == TOK_KW_TRUE || p->cur.kind == TOK_KW_FALSE ||
        p->cur.kind == TOK_STR || p->cur.kind == TOK_IDENT) {
        ExprKind k = (p->cur.kind == TOK_INT) ? EXPR_INT :
                     (p->cur.kind == TOK_STR) ? EXPR_STR :
                     (p->cur.kind == TOK_KW_TRUE || p->cur.kind == TOK_KW_FALSE) ? EXPR_BOOL : EXPR_VAR;
        char *txt = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        Expr *base;
        if (k == EXPR_VAR && match(p, TOK_LPAREN)) {
            base = new_expr(EXPR_CALL, line);
            base->text = txt;
            if (p->cur.kind != TOK_RPAREN) {
                for (;;) {
                    if (base->arg_count >= MAX_ARGS) {
                        fprintf(stderr, "parse error line %d: too many arguments\n", p->cur.line);
                        exit(1);
                    }
                    base->args[base->arg_count++] = parse_expr(p);
                    if (!match(p, TOK_COMMA)) break;
                }
            }
            expect(p, TOK_RPAREN, "')'");
        } else if (k == EXPR_VAR && p->cur.kind == TOK_LBRACE && isupper((unsigned char)txt[0])) {
            expect(p, TOK_LBRACE, "'{'");
            base = new_expr(EXPR_STRUCT_LIT, line);
            base->text = txt;
            while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
                if (base->init_field_count >= MAX_FIELDS) {
                    fprintf(stderr, "parse error line %d: too many struct fields\n", p->cur.line);
                    exit(1);
                }
                int idx = base->init_field_count++;
                base->field_names[idx] = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
                advance(p);
                expect(p, TOK_COLON, "':'");
                base->field_vals[idx] = parse_expr(p);
                if (!match(p, TOK_COMMA)) break;
            }
            expect(p, TOK_RBRACE, "'}'");
        } else {
            base = new_expr(k, line);
            base->text = txt;
        }
        return parse_postfix(p, base);
    }
    if (match(p, TOK_LPAREN)) {
        Expr *inner = parse_expr(p);
        expect(p, TOK_RPAREN, "')'");
        return parse_postfix(p, inner);
    }
    fprintf(stderr, "parse error line %d: unexpected '%s'\n", p->cur.line, p->cur.lexeme);
    exit(1);
}

static Expr *parse_unary(Parser *p) {
    int line = p->cur.line;
    Expr *e;
    if (p->cur.kind == TOK_BANG || p->cur.kind == TOK_MINUS || p->cur.kind == TOK_TILDE ||
        p->cur.kind == TOK_STAR || p->cur.kind == TOK_BITAND) {
        Expr *u = new_expr(EXPR_UNARY, line);
        snprintf(u->op, sizeof(u->op), "%s", p->cur.lexeme);
        advance(p);
        u->left = parse_unary(p);
        e = u;
    } else {
        e = parse_primary(p);
    }
    while (p->cur.kind == TOK_KW_AS) {
        int cline = p->cur.line;
        advance(p);
        Expr *c = new_expr(EXPR_CAST, cline);
        c->left = e;
        c->cast_type = parse_type_info(p);
        e = c;
    }
    return e;
}

static Expr *parse_mul(Parser *p) {
    Expr *left = parse_unary(p);
    while (p->cur.kind == TOK_STAR || p->cur.kind == TOK_SLASH || p->cur.kind == TOK_PERCENT) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_unary(p);
        left = bin;
    }
    return left;
}

static Expr *parse_add(Parser *p) {
    Expr *left = parse_mul(p);
    while (p->cur.kind == TOK_PLUS || p->cur.kind == TOK_MINUS) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_mul(p);
        left = bin;
    }
    return left;
}

static Expr *parse_shift(Parser *p) {
    Expr *left = parse_add(p);
    while (p->cur.kind == TOK_SHL || p->cur.kind == TOK_SHR) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_add(p);
        left = bin;
    }
    return left;
}

static Expr *parse_cmp(Parser *p) {
    Expr *left = parse_shift(p);
    while (p->cur.kind == TOK_LT || p->cur.kind == TOK_GT || p->cur.kind == TOK_LE ||
           p->cur.kind == TOK_GE || p->cur.kind == TOK_EQ || p->cur.kind == TOK_NEQ) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_shift(p);
        left = bin;
    }
    return left;
}

static Expr *parse_bitand(Parser *p) {
    Expr *left = parse_cmp(p);
    while (p->cur.kind == TOK_BITAND) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "&");
        advance(p);
        bin->left = left;
        bin->right = parse_cmp(p);
        left = bin;
    }
    return left;
}

static Expr *parse_bitxor(Parser *p) {
    Expr *left = parse_bitand(p);
    while (p->cur.kind == TOK_BITXOR) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "^");
        advance(p);
        bin->left = left;
        bin->right = parse_bitand(p);
        left = bin;
    }
    return left;
}

static Expr *parse_bitor(Parser *p) {
    Expr *left = parse_bitxor(p);
    while (p->cur.kind == TOK_BITOR) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "|");
        advance(p);
        bin->left = left;
        bin->right = parse_bitxor(p);
        left = bin;
    }
    return left;
}

static Expr *parse_and(Parser *p) {
    Expr *left = parse_bitor(p);
    while (p->cur.kind == TOK_AND) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "&&");
        advance(p);
        bin->left = left;
        bin->right = parse_bitor(p);
        left = bin;
    }
    return left;
}

static Expr *parse_or(Parser *p) {
    Expr *left = parse_and(p);
    while (p->cur.kind == TOK_OR) {
        int line = p->cur.line;
        Expr *bin = new_expr(EXPR_BINARY, line);
        snprintf(bin->op, sizeof(bin->op), "||");
        advance(p);
        bin->left = left;
        bin->right = parse_and(p);
        left = bin;
    }
    return left;
}

static Expr *parse_expr(Parser *p) { return parse_or(p); }
static Stmt *parse_stmt(Parser *p);

static int is_valid_lval(const Expr *e) {
    if (!e) return 0;
    if (e->kind == EXPR_VAR || e->kind == EXPR_INDEX || e->kind == EXPR_FIELD) return 1;
    if (e->kind == EXPR_UNARY && strcmp(e->op, "*") == 0) return 1;
    return 0;
}

static Stmt *parse_block(Parser *p) {
    expect(p, TOK_LBRACE, "'{'");
    Stmt *head = NULL, *tail = NULL;
    while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
        Stmt *s = parse_stmt(p);
        if (!head) head = tail = s; else { tail->next = s; tail = s; }
    }
    expect(p, TOK_RBRACE, "'}'");
    return head;
}

static Stmt *parse_stmt(Parser *p) {
    int line = p->cur.line;
    if (match(p, TOK_KW_LET)) {
        Stmt *s = new_stmt(STMT_LET, line);
        s->name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        if (match(p, TOK_COLON)) {
            s->declared_type = parse_type_info(p);
            s->has_declared_type = 1;
        }
        expect(p, TOK_ASSIGN, "'='");
        s->expr = parse_expr(p);
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    if (match(p, TOK_KW_SWITCH)) {
        Stmt *s = new_stmt(STMT_SWITCH, line);
        expect(p, TOK_LPAREN, "'('");
        s->expr = parse_expr(p);
        expect(p, TOK_RPAREN, "')'");
        expect(p, TOK_LBRACE, "'{'");
        while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
            if (match(p, TOK_KW_CASE)) {
                if (s->case_count >= MAX_CASES) {
                    fprintf(stderr, "parse error line %d: too many switch cases\n", p->cur.line);
                    exit(1);
                }
                int idx = s->case_count++;
                s->cases[idx].match_expr = parse_expr(p);
                expect(p, TOK_COLON, "':'");
                s->cases[idx].body = parse_block(p);
            } else if (match(p, TOK_KW_DEFAULT)) {
                expect(p, TOK_COLON, "':'");
                s->default_block = parse_block(p);
            } else {
                fprintf(stderr, "parse error line %d: expected 'case' or 'default', got '%s'\n",
                        p->cur.line, p->cur.lexeme);
                exit(1);
            }
        }
        expect(p, TOK_RBRACE, "'}'");
        return s;
    }
    if (match(p, TOK_KW_FOR)) {
        if (p->cur.kind != TOK_IDENT) {
            fprintf(stderr, "parse error line %d: expected loop variable after 'for'\n", p->cur.line);
            exit(1);
        }
        char *var_name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        expect(p, TOK_KW_IN, "'in'");
        Expr *first_expr = parse_expr(p);
        if (match(p, TOK_DOTDOT)) {
            Stmt *s = new_stmt(STMT_FOR_RANGE, line);
            s->name = var_name;
            s->expr = first_expr;
            s->range_end = parse_expr(p);
            s->then_block = parse_block(p);
            return s;
        }
        Stmt *s = new_stmt(STMT_FOR_EACH, line);
        s->name = var_name;
        s->expr = first_expr;
        s->then_block = parse_block(p);
        return s;
    }
    if (match(p, TOK_KW_IF)) {
        Stmt *s = new_stmt(STMT_IF, line);
        s->expr = parse_expr(p);
        s->then_block = parse_block(p);
        if (match(p, TOK_KW_ELSE)) {
            if (p->cur.kind == TOK_KW_IF) s->else_block = parse_stmt(p);
            else s->else_block = parse_block(p);
        }
        return s;
    }
    if (match(p, TOK_KW_WHILE)) {
        Stmt *s = new_stmt(STMT_WHILE, line);
        s->expr = parse_expr(p);
        s->then_block = parse_block(p);
        return s;
    }
    if (match(p, TOK_KW_BREAK)) {
        expect(p, TOK_SEMI, "';'");
        return new_stmt(STMT_BREAK, line);
    }
    if (match(p, TOK_KW_CONTINUE)) {
        expect(p, TOK_SEMI, "';'");
        return new_stmt(STMT_CONTINUE, line);
    }
    if (match(p, TOK_KW_RETURN)) {
        Stmt *s = new_stmt(STMT_RETURN, line);
        if (p->cur.kind != TOK_SEMI) s->expr = parse_expr(p);
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    if (match(p, TOK_KW_PRINT)) {
        Stmt *s = new_stmt(STMT_PRINT, line);
        expect(p, TOK_LPAREN, "'('");
        s->expr = parse_expr(p);
        expect(p, TOK_RPAREN, "')'");
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    Expr *lhs = parse_expr(p);
    char aop[4];
    if (is_assign_tok(p->cur.kind, aop)) {
        if (!is_valid_lval(lhs)) {
            fprintf(stderr, "parse error line %d: invalid assignment target\n", line);
            exit(1);
        }
        advance(p);
        Expr *rhs = parse_expr(p);
        expect(p, TOK_SEMI, "';'");
        Stmt *s = new_stmt(STMT_LVAL_ASSIGN, line);
        s->expr = lhs;
        snprintf(s->op, sizeof(s->op), "%s", aop);
        s->rhs_expr = rhs;
        return s;
    }
    Stmt *s = new_stmt(STMT_EXPR, line);
    s->expr = lhs;
    expect(p, TOK_SEMI, "';'");
    return s;
}

static ConstDecl parse_const(Parser *p) {
    int line = p->cur.line;
    expect(p, TOK_KW_CONST, "'const'");
    ConstDecl cd = {0};
    cd.line = line;
    cd.name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
    advance(p);
    if (match(p, TOK_COLON)) {
        cd.type = parse_type_info(p);
        cd.has_type = 1;
    }
    expect(p, TOK_ASSIGN, "'='");
    cd.expr = parse_expr(p);
    expect(p, TOK_SEMI, "';'");
    return cd;
}

static StructDecl parse_struct(Parser *p) {
    expect(p, TOK_KW_STRUCT, "'struct'");
    StructDecl sd = {0};
    sd.name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
    advance(p);
    expect(p, TOK_LBRACE, "'{'");
    while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
        if (sd.field_count >= MAX_FIELDS) {
            fprintf(stderr, "parse error line %d: too many fields\n", p->cur.line);
            exit(1);
        }
        int idx = sd.field_count++;
        sd.fields[idx].name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        expect(p, TOK_COLON, "':'");
        sd.fields[idx].type = parse_type_info(p);
        match(p, TOK_COMMA);
    }
    expect(p, TOK_RBRACE, "'}'");
    match(p, TOK_SEMI);
    return sd;
}

static EnumDecl parse_enum(Parser *p) {
    expect(p, TOK_KW_ENUM, "'enum'");
    EnumDecl ed = {0};
    ed.name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
    advance(p);
    expect(p, TOK_LBRACE, "'{'");
    long next_val = 0;
    while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
        if (ed.variant_count >= MAX_ENUM_VARIANTS) {
            fprintf(stderr, "parse error line %d: too many enum variants\n", p->cur.line);
            exit(1);
        }
        int idx = ed.variant_count++;
        ed.variants[idx].name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        if (match(p, TOK_ASSIGN)) {
            int neg = match(p, TOK_MINUS);
            long v = parse_int_literal(p->cur.lexeme);
            advance(p);
            next_val = neg ? -v : v;
        }
        ed.variants[idx].value = next_val;
        next_val++;
        match(p, TOK_COMMA);
    }
    expect(p, TOK_RBRACE, "'}'");
    match(p, TOK_SEMI);
    return ed;
}

static FnDecl parse_fn(Parser *p) {
    expect(p, TOK_KW_FN, "'fn'");
    FnDecl fn = {0};
    char *first = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
    advance(p);
    if (match(p, TOK_DOT)) {
        snprintf(fn.owner_struct, sizeof(fn.owner_struct), "%s", first);
        free(first);
        fn.is_method = 1;
        fn.name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
    } else {
        fn.name = first;
    }
    expect(p, TOK_LPAREN, "'('");
    if (p->cur.kind != TOK_RPAREN) {
        for (;;) {
            if (fn.param_count >= MAX_PARAMS) {
                fprintf(stderr, "parse error line %d: too many parameters\n", p->cur.line);
                exit(1);
            }
            int idx = fn.param_count++;
            fn.params[idx] = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
            fn.param_types[idx] = make_type(TY_I32, TY_VOID, NULL);
            advance(p);
            if (match(p, TOK_COLON)) {
                fn.param_types[idx] = parse_type_info(p);
            }
            if (!match(p, TOK_COMMA)) break;
        }
    }
    expect(p, TOK_RPAREN, "')'");
    fn.ret_type = make_type(TY_VOID, TY_VOID, NULL);
    if (match(p, TOK_ARROW)) {
        fn.ret_type = parse_type_info(p);
    }
    fn.body = parse_block(p);
    return fn;
}

typedef struct { char *name; TypeInfo type; int is_const; } Sym;
typedef struct { Sym syms[256]; int count; int in_loop; } TypeEnv;

static int tenv_mark(const TypeEnv *env) { return env->count; }
static void tenv_restore(TypeEnv *env, int mark) { env->count = mark; }

static const Sym *sym_lookup(const TypeEnv *env, const char *name, int line) {
    for (int i = env->count - 1; i >= 0; i--) {
        if (strcmp(env->syms[i].name, name) == 0) return &env->syms[i];
    }
    fprintf(stderr, "type error line %d: undeclared variable '%s'\n", line, name);
    exit(1);
}

static TypeInfo sym_get(const TypeEnv *env, const char *name, int line) {
    return sym_lookup(env, name, line)->type;
}

static void sym_add_ex(TypeEnv *env, const char *name, TypeInfo t, int is_const) {
    if (env->count < 256) {
        env->syms[env->count].name = xstrdup_n(name, strlen(name));
        env->syms[env->count].type = t;
        env->syms[env->count].is_const = is_const;
        env->count++;
    }
}

static void sym_add(TypeEnv *env, const char *name, TypeInfo t) {
    sym_add_ex(env, name, t, 0);
}

static const StructDecl *find_struct(const Program *prog, const char *name, int line) {
    for (int i = 0; i < prog->struct_count; i++) {
        if (strcmp(prog->structs[i].name, name) == 0) return &prog->structs[i];
    }
    fprintf(stderr, "type error line %d: unknown struct '%s'\n", line, name);
    exit(1);
}

static const EnumDecl *find_enum(const Program *prog, const char *name) {
    for (int i = 0; i < prog->enum_count; i++) {
        if (strcmp(prog->enums[i].name, name) == 0) return &prog->enums[i];
    }
    return NULL;
}

static long enum_variant_val(const EnumDecl *ed, const char *variant, int line) {
    for (int i = 0; i < ed->variant_count; i++) {
        if (strcmp(ed->variants[i].name, variant) == 0) return ed->variants[i].value;
    }
    fprintf(stderr, "type error line %d: enum '%s' has no variant '%s'\n", line, ed->name, variant);
    exit(1);
}

static TypeInfo struct_field_type(const StructDecl *sd, const char *field, int line) {
    for (int i = 0; i < sd->field_count; i++) {
        if (strcmp(sd->fields[i].name, field) == 0) return sd->fields[i].type;
    }
    fprintf(stderr, "type error line %d: struct '%s' has no field '%s'\n", line, sd->name, field);
    exit(1);
}

static const FnDecl *find_fn(const Program *prog, const char *name, int line) {
    for (int i = 0; i < prog->fn_count; i++) {
        if (!prog->fns[i].is_method && strcmp(prog->fns[i].name, name) == 0) return &prog->fns[i];
    }
    fprintf(stderr, "error line %d: undefined function '%s'\n", line, name);
    exit(1);
}

static const FnDecl *find_method(const Program *prog, const char *owner, const char *name, int line) {
    for (int i = 0; i < prog->fn_count; i++) {
        if (prog->fns[i].is_method &&
            strcmp(prog->fns[i].owner_struct, owner) == 0 &&
            strcmp(prog->fns[i].name, name) == 0) {
            return &prog->fns[i];
        }
    }
    fprintf(stderr, "type error line %d: struct '%s' has no method '%s'\n", line, owner, name);
    exit(1);
}

static long sizeof_type_info_prog(const Program *prog, TypeInfo t, int line) {
    switch (t.kind) {
        case TY_I8:
        case TY_U8:    return 1;
        case TY_I16:
        case TY_U16:   return 2;
        case TY_I32:
        case TY_U32:   return 4;
        case TY_I64:
        case TY_U64:
        case TY_USIZE: return 8;
        case TY_BOOL:  return 1;
        case TY_STR:   return (long)sizeof(void *);
        case TY_PTR:   return (long)sizeof(void *);
        case TY_ARRAY: return (long)sizeof(void *);
        case TY_VOID:  return 0;
        case TY_STRUCT: {
            const StructDecl *sd = find_struct(prog, t.struct_name, line);
            long total = 0;
            for (int i = 0; i < sd->field_count; i++) {
                total += sizeof_type_info_prog(prog, sd->fields[i].type, line);
            }
            return total;
        }
        default:       return 0;
    }
}

static TypeInfo check_expr(const Program *prog, TypeEnv *env, const Expr *e);
static void check_stmts(const Program *prog, TypeEnv *env, const Stmt *s, TypeInfo expected_ret);

static void check_compound_target(TypeInfo target_t, const char *op, TypeInfo rhs_t, const char *where, int line) {
    if (strcmp(op, "=") == 0) {
        if (!type_eq(target_t, rhs_t)) {
            fprintf(stderr, "type error line %d: cannot assign %s to '%s' of type %s\n",
                    line, type_info_str(rhs_t), where, type_info_str(target_t));
            exit(1);
        }
        return;
    }
    if (!is_int_type(target_t.kind) || !is_int_type(rhs_t.kind)) {
        fprintf(stderr, "type error line %d: '%s=' requires integer operands on '%s'\n", line, op, where);
        exit(1);
    }
}

static void check_lval_assign(const Program *prog, TypeEnv *env, const Expr *lhs,
                              const char *op, const Expr *rhs, int line) {
    if (!lhs) {
        fprintf(stderr, "type error line %d: missing assignment target\n", line);
        exit(1);
    }
    TypeInfo rt = check_expr(prog, env, rhs);
    if (lhs->kind == EXPR_VAR) {
        const Sym *sym = sym_lookup(env, lhs->text, line);
        if (sym->is_const) {
            fprintf(stderr, "type error line %d: cannot assign to constant '%s'\n", line, lhs->text);
            exit(1);
        }
        check_compound_target(sym->type, op, rt, lhs->text, line);
        return;
    }
    if (lhs->kind == EXPR_UNARY && strcmp(lhs->op, "*") == 0) {
        TypeInfo pt = check_expr(prog, env, lhs->left);
        if (pt.kind != TY_PTR || !pt.pointee) {
            fprintf(stderr, "type error line %d: dereference assignment requires pointer, got %s\n",
                    line, type_info_str(pt));
            exit(1);
        }
        check_compound_target(*pt.pointee, op, rt, "*ptr", line);
        return;
    }
    if (lhs->kind == EXPR_INDEX) {
        TypeInfo at = check_expr(prog, env, lhs->left);
        TypeInfo it = check_expr(prog, env, lhs->right);
        if (at.kind != TY_ARRAY) {
            fprintf(stderr, "type error line %d: cannot index assign non-array %s\n",
                    line, type_info_str(at));
            exit(1);
        }
        if (!is_int_type(it.kind)) {
            fprintf(stderr, "type error line %d: index must be integer, got %s\n", line, type_info_str(it));
            exit(1);
        }
        check_compound_target(array_elem_type_info(at), op, rt, "element", line);
        return;
    }
    if (lhs->kind == EXPR_FIELD) {
        TypeInfo bt = check_expr(prog, env, lhs->left);
        if (bt.kind == TY_PTR && bt.pointee && bt.pointee->kind == TY_STRUCT) {
            const StructDecl *sd = find_struct(prog, bt.pointee->struct_name, line);
            TypeInfo ft = struct_field_type(sd, lhs->field, line);
            check_compound_target(ft, op, rt, lhs->field, line);
            return;
        }
        if (bt.kind != TY_STRUCT) {
            fprintf(stderr, "type error line %d: cannot assign field '%s' on non-struct %s\n",
                    line, lhs->field, type_info_str(bt));
            exit(1);
        }
        const StructDecl *sd = find_struct(prog, bt.struct_name, line);
        TypeInfo ft = struct_field_type(sd, lhs->field, line);
        check_compound_target(ft, op, rt, lhs->field, line);
        return;
    }
    fprintf(stderr, "type error line %d: invalid assignment target\n", line);
    exit(1);
}

static TypeInfo check_expr(const Program *prog, TypeEnv *env, const Expr *e) {
    if (!e) return make_type(TY_VOID, TY_VOID, NULL);
    int line = e->line;
    if (e->kind == EXPR_INT) return make_type(TY_I32, TY_VOID, NULL);
    if (e->kind == EXPR_BOOL) return make_type(TY_BOOL, TY_VOID, NULL);
    if (e->kind == EXPR_STR) return make_type(TY_STR, TY_VOID, NULL);
    if (e->kind == EXPR_VAR) return sym_get(env, e->text, line);
    if (e->kind == EXPR_SIZEOF_TYPE) {
        (void)sizeof_type_info_prog(prog, e->sizeof_type, line);
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_SIZEOF_EXPR) {
        TypeInfo inner_t = check_expr(prog, env, e->left);
        (void)sizeof_type_info_prog(prog, inner_t, line);
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_STRUCT_LIT) {
        const StructDecl *sd = find_struct(prog, e->text, line);
        for (int i = 0; i < e->init_field_count; i++) {
            TypeInfo ft = struct_field_type(sd, e->field_names[i], line);
            TypeInfo vt = check_expr(prog, env, e->field_vals[i]);
            if (!type_eq(ft, vt)) {
                fprintf(stderr, "type error line %d: field '%s' of %s expected %s, got %s\n",
                        line, e->field_names[i], sd->name, type_info_str(ft), type_info_str(vt));
                exit(1);
            }
        }
        return make_type(TY_STRUCT, TY_VOID, sd->name);
    }
    if (e->kind == EXPR_FIELD) {
        if (e->left && e->left->kind == EXPR_VAR) {
            const EnumDecl *ed = find_enum(prog, e->left->text);
            if (ed) {
                (void)enum_variant_val(ed, e->field, line);
                return make_type(TY_I32, TY_VOID, NULL);
            }
        }
        TypeInfo bt = check_expr(prog, env, e->left);
        if (bt.kind == TY_PTR && bt.pointee && bt.pointee->kind == TY_STRUCT) {
            const StructDecl *sd = find_struct(prog, bt.pointee->struct_name, line);
            return struct_field_type(sd, e->field, line);
        }
        if (bt.kind != TY_STRUCT) {
            fprintf(stderr, "type error line %d: cannot access field '%s' on non-struct %s\n",
                    line, e->field, type_info_str(bt));
            exit(1);
        }
        const StructDecl *sd = find_struct(prog, bt.struct_name, line);
        return struct_field_type(sd, e->field, line);
    }
    if (e->kind == EXPR_METHOD_CALL) {
        TypeInfo rt = check_expr(prog, env, e->left);
        const char *sname = NULL;
        int recv_is_ptr = 0;
        if (rt.kind == TY_STRUCT) {
            sname = rt.struct_name;
        } else if (rt.kind == TY_PTR && rt.pointee && rt.pointee->kind == TY_STRUCT) {
            sname = rt.pointee->struct_name;
            recv_is_ptr = 1;
        } else {
            fprintf(stderr, "type error line %d: method call '%s' requires struct or pointer to struct, got %s\n",
                    line, e->field, type_info_str(rt));
            exit(1);
        }
        const FnDecl *fn = find_method(prog, sname, e->field, line);
        if (fn->param_count < 1) {
            fprintf(stderr, "type error line %d: method '%s.%s' missing self parameter\n", line, sname, e->field);
            exit(1);
        }
        TypeInfo self_t = fn->param_types[0];
        if (self_t.kind == TY_PTR) {
            if (!recv_is_ptr && !is_valid_lval(e->left)) {
                fprintf(stderr, "type error line %d: method '%s.%s' requires addressable receiver for *%s\n",
                        line, sname, e->field, sname);
                exit(1);
            }
        } else if (!type_eq(rt, self_t)) {
            fprintf(stderr, "type error line %d: method '%s.%s' self expected %s, got %s\n",
                    line, sname, e->field, type_info_str(self_t), type_info_str(rt));
            exit(1);
        }
        int expected_user_args = fn->param_count - 1;
        if (expected_user_args != e->arg_count) {
            fprintf(stderr, "type error line %d: method '%s.%s' expects %d args, got %d\n",
                    line, sname, e->field, expected_user_args, e->arg_count);
            exit(1);
        }
        for (int i = 0; i < e->arg_count; i++) {
            TypeInfo at = check_expr(prog, env, e->args[i]);
            if (!type_eq(at, fn->param_types[i + 1])) {
                fprintf(stderr, "type error line %d: arg %d of '%s.%s' expected %s, got %s\n",
                        line, i + 1, sname, e->field, type_info_str(fn->param_types[i + 1]), type_info_str(at));
                exit(1);
            }
        }
        return fn->ret_type;
    }
    if (e->kind == EXPR_ARRAY_LIT) {
        if (e->elem_count == 0) {
            fprintf(stderr, "type error line %d: empty array literal requires explicit type annotation\n", line);
            exit(1);
        }
        TypeInfo first = check_expr(prog, env, e->elems[0]);
        for (int i = 1; i < e->elem_count; i++) {
            TypeInfo cur = check_expr(prog, env, e->elems[i]);
            if (!type_eq(first, cur)) {
                fprintf(stderr, "type error line %d: array element %d expected %s, got %s\n",
                        line, i + 1, type_info_str(first), type_info_str(cur));
                exit(1);
            }
        }
        return make_array_type_info(first);
    }
    if (e->kind == EXPR_INDEX) {
        TypeInfo at = check_expr(prog, env, e->left);
        TypeInfo it = check_expr(prog, env, e->right);
        if (!is_int_type(it.kind)) {
            fprintf(stderr, "type error line %d: index must be integer, got %s\n", line, type_info_str(it));
            exit(1);
        }
        if (at.kind == TY_STR) return make_type(TY_STR, TY_VOID, NULL);
        if (at.kind != TY_ARRAY) {
            fprintf(stderr, "type error line %d: cannot index non-array/non-str type %s\n", line, type_info_str(at));
            exit(1);
        }
        return array_elem_type_info(at);
    }
    if (e->kind == EXPR_UNARY) {
        if (strcmp(e->op, "&") == 0) {
            if (!e->left || e->left->kind != EXPR_VAR) {
                fprintf(stderr, "type error line %d: '&' requires a variable target\n", line);
                exit(1);
            }
            TypeInfo vt = sym_get(env, e->left->text, line);
            return make_ptr_type(vt);
        }
        if (strcmp(e->op, "*") == 0) {
            TypeInfo pt = check_expr(prog, env, e->left);
            if (pt.kind != TY_PTR || !pt.pointee) {
                fprintf(stderr, "type error line %d: cannot dereference non-pointer %s\n", line, type_info_str(pt));
                exit(1);
            }
            return *pt.pointee;
        }
        TypeInfo ot = check_expr(prog, env, e->left);
        if (strcmp(e->op, "!") == 0) {
            if (ot.kind != TY_BOOL) {
                fprintf(stderr, "type error line %d: '!' requires bool, got %s\n", line, type_info_str(ot));
                exit(1);
            }
            return make_type(TY_BOOL, TY_VOID, NULL);
        }
        if (strcmp(e->op, "-") == 0 || strcmp(e->op, "~") == 0) {
            if (!is_int_type(ot.kind)) {
                fprintf(stderr, "type error line %d: unary '%s' requires integer, got %s\n", line, e->op, type_info_str(ot));
                exit(1);
            }
            return ot;
        }
    }
    if (e->kind == EXPR_CALL) {
        if (strcmp(e->text, "assert") == 0) {
            if (e->arg_count != 1) {
                fprintf(stderr, "type error line %d: 'assert' expects 1 argument, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo ct = check_expr(prog, env, e->args[0]);
            if (ct.kind != TY_BOOL) {
                fprintf(stderr, "type error line %d: 'assert' requires bool, got %s\n", line, type_info_str(ct));
                exit(1);
            }
            return make_type(TY_VOID, TY_VOID, NULL);
        }
        if (strcmp(e->text, "len") == 0) {
            if (e->arg_count != 1) {
                fprintf(stderr, "type error line %d: 'len' expects 1 argument, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo at = check_expr(prog, env, e->args[0]);
            if (at.kind != TY_ARRAY && at.kind != TY_STR) {
                fprintf(stderr, "type error line %d: 'len' requires array or str, got %s\n", line, type_info_str(at));
                exit(1);
            }
            return make_type(TY_I32, TY_VOID, NULL);
        }
        if (strcmp(e->text, "str") == 0) {
            if (e->arg_count != 1) {
                fprintf(stderr, "type error line %d: 'str' expects 1 argument, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo vt = check_expr(prog, env, e->args[0]);
            if (!is_int_type(vt.kind) && vt.kind != TY_BOOL && vt.kind != TY_STR) {
                fprintf(stderr, "type error line %d: 'str' cannot convert %s\n", line, type_info_str(vt));
                exit(1);
            }
            return make_type(TY_STR, TY_VOID, NULL);
        }
        if (strcmp(e->text, "push") == 0) {
            if (e->arg_count != 2) {
                fprintf(stderr, "type error line %d: 'push' expects 2 arguments, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo at = check_expr(prog, env, e->args[0]);
            TypeInfo vt = check_expr(prog, env, e->args[1]);
            if (at.kind != TY_ARRAY) {
                fprintf(stderr, "type error line %d: 'push' first arg must be array, got %s\n", line, type_info_str(at));
                exit(1);
            }
            TypeInfo elem_t = array_elem_type_info(at);
            if (!type_eq(vt, elem_t)) {
                fprintf(stderr, "type error line %d: 'push' value expected %s, got %s\n",
                        line, type_info_str(elem_t), type_info_str(vt));
                exit(1);
            }
            return make_type(TY_VOID, TY_VOID, NULL);
        }
        if (strcmp(e->text, "pop") == 0) {
            if (e->arg_count != 1) {
                fprintf(stderr, "type error line %d: 'pop' expects 1 argument, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo at = check_expr(prog, env, e->args[0]);
            if (at.kind != TY_ARRAY) {
                fprintf(stderr, "type error line %d: 'pop' requires array, got %s\n", line, type_info_str(at));
                exit(1);
            }
            return array_elem_type_info(at);
        }
        if (strcmp(e->text, "mmio_read_u32") == 0) {
            if (e->arg_count != 1) {
                fprintf(stderr, "type error line %d: 'mmio_read_u32' expects 1 argument, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo at = check_expr(prog, env, e->args[0]);
            if (!is_int_type(at.kind) && at.kind != TY_PTR) {
                fprintf(stderr, "type error line %d: 'mmio_read_u32' address must be integer or pointer, got %s\n",
                        line, type_info_str(at));
                exit(1);
            }
            return make_type(TY_U32, TY_VOID, NULL);
        }
        if (strcmp(e->text, "mmio_write_u32") == 0) {
            if (e->arg_count != 2) {
                fprintf(stderr, "type error line %d: 'mmio_write_u32' expects 2 arguments, got %d\n", line, e->arg_count);
                exit(1);
            }
            TypeInfo at = check_expr(prog, env, e->args[0]);
            TypeInfo vt = check_expr(prog, env, e->args[1]);
            if (!is_int_type(at.kind) && at.kind != TY_PTR) {
                fprintf(stderr, "type error line %d: 'mmio_write_u32' address must be integer or pointer, got %s\n",
                        line, type_info_str(at));
                exit(1);
            }
            if (!is_int_type(vt.kind)) {
                fprintf(stderr, "type error line %d: 'mmio_write_u32' value must be integer, got %s\n",
                        line, type_info_str(vt));
                exit(1);
            }
            return make_type(TY_VOID, TY_VOID, NULL);
        }
        const FnDecl *fn = find_fn(prog, e->text, line);
        if (fn->param_count != e->arg_count) {
            fprintf(stderr, "type error line %d: '%s' expects %d args, got %d\n",
                    line, e->text, fn->param_count, e->arg_count);
            exit(1);
        }
        for (int i = 0; i < e->arg_count; i++) {
            TypeInfo at = check_expr(prog, env, e->args[i]);
            if (!type_eq(at, fn->param_types[i])) {
                fprintf(stderr, "type error line %d: arg %d of '%s' expected %s, got %s\n",
                        line, i + 1, e->text, type_info_str(fn->param_types[i]), type_info_str(at));
                exit(1);
            }
        }
        return fn->ret_type;
    }
    if (e->kind == EXPR_BINARY) {
        TypeInfo lt = check_expr(prog, env, e->left);
        TypeInfo rt = check_expr(prog, env, e->right);
        if (strcmp(e->op, "+") == 0) {
            if (lt.kind == TY_STR && rt.kind == TY_STR) return make_type(TY_STR, TY_VOID, NULL);
            if (is_int_type(lt.kind) && is_int_type(rt.kind)) return make_type(TY_I32, TY_VOID, NULL);
            fprintf(stderr, "type error line %d: '+' requires integer+integer or str+str, got %s and %s\n",
                    line, type_info_str(lt), type_info_str(rt));
            exit(1);
        }
        if (strcmp(e->op, "-") == 0 || strcmp(e->op, "*") == 0 ||
            strcmp(e->op, "/") == 0 || strcmp(e->op, "%") == 0 ||
            strcmp(e->op, "&") == 0 || strcmp(e->op, "|") == 0 ||
            strcmp(e->op, "^") == 0 || strcmp(e->op, "<<") == 0 ||
            strcmp(e->op, ">>") == 0) {
            if (!is_int_type(lt.kind) || !is_int_type(rt.kind)) {
                fprintf(stderr, "type error line %d: '%s' requires integer operands, got %s and %s\n",
                        line, e->op, type_info_str(lt), type_info_str(rt));
                exit(1);
            }
            return make_type(TY_I32, TY_VOID, NULL);
        }
        if (strcmp(e->op, "<") == 0 || strcmp(e->op, ">") == 0 ||
            strcmp(e->op, "<=") == 0 || strcmp(e->op, ">=") == 0) {
            if (!is_int_type(lt.kind) || !is_int_type(rt.kind)) {
                fprintf(stderr, "type error line %d: '%s' requires integer operands\n", line, e->op);
                exit(1);
            }
            return make_type(TY_BOOL, TY_VOID, NULL);
        }
        if (strcmp(e->op, "==") == 0 || strcmp(e->op, "!=") == 0) {
            if (!type_eq(lt, rt)) {
                fprintf(stderr, "type error line %d: '%s' requires matching types, got %s and %s\n",
                        line, e->op, type_info_str(lt), type_info_str(rt));
                exit(1);
            }
            return make_type(TY_BOOL, TY_VOID, NULL);
        }
        if (strcmp(e->op, "&&") == 0 || strcmp(e->op, "||") == 0) {
            if (lt.kind != TY_BOOL || rt.kind != TY_BOOL) {
                fprintf(stderr, "type error line %d: '%s' requires bool operands, got %s and %s\n",
                        line, e->op, type_info_str(lt), type_info_str(rt));
                exit(1);
            }
            return make_type(TY_BOOL, TY_VOID, NULL);
        }
    }
    if (e->kind == EXPR_CAST) return e->cast_type;
    return make_type(TY_VOID, TY_VOID, NULL);
}

static void check_stmts(const Program *prog, TypeEnv *env, const Stmt *s, TypeInfo expected_ret) {
    while (s) {
        int line = s->line;
        switch (s->kind) {
            case STMT_LET: {
                TypeInfo et = check_expr(prog, env, s->expr);
                TypeInfo dt = s->has_declared_type ? s->declared_type : et;
                if (!type_eq(et, dt)) {
                    fprintf(stderr, "type error line %d: let '%s' expected %s, got %s\n",
                            line, s->name, type_info_str(dt), type_info_str(et));
                    exit(1);
                }
                sym_add(env, s->name, dt);
                break;
            }
            case STMT_LVAL_ASSIGN:
                check_lval_assign(prog, env, s->expr, s->op, s->rhs_expr, line);
                break;
            case STMT_SWITCH: {
                TypeInfo st = check_expr(prog, env, s->expr);
                for (int i = 0; i < s->case_count; i++) {
                    TypeInfo ct = check_expr(prog, env, s->cases[i].match_expr);
                    if (!type_eq(st, ct)) {
                        fprintf(stderr, "type error line %d: switch case expected %s, got %s\n",
                                line, type_info_str(st), type_info_str(ct));
                        exit(1);
                    }
                    int m = tenv_mark(env);
                    check_stmts(prog, env, s->cases[i].body, expected_ret);
                    tenv_restore(env, m);
                }
                if (s->default_block) {
                    int m = tenv_mark(env);
                    check_stmts(prog, env, s->default_block, expected_ret);
                    tenv_restore(env, m);
                }
                break;
            }
            case STMT_FOR_RANGE: {
                TypeInfo st = check_expr(prog, env, s->expr);
                TypeInfo et = check_expr(prog, env, s->range_end);
                if (!is_int_type(st.kind) || !is_int_type(et.kind)) {
                    fprintf(stderr, "type error line %d: for range bounds must be integer\n", line);
                    exit(1);
                }
                int m = tenv_mark(env);
                sym_add(env, s->name, make_type(TY_I32, TY_VOID, NULL));
                int prev_loop = env->in_loop;
                env->in_loop = 1;
                check_stmts(prog, env, s->then_block, expected_ret);
                env->in_loop = prev_loop;
                tenv_restore(env, m);
                break;
            }
            case STMT_FOR_EACH: {
                TypeInfo at = check_expr(prog, env, s->expr);
                if (at.kind != TY_ARRAY) {
                    fprintf(stderr, "type error line %d: for-in collection must be array, got %s\n",
                            line, type_info_str(at));
                    exit(1);
                }
                int m = tenv_mark(env);
                sym_add(env, s->name, array_elem_type_info(at));
                int prev_loop = env->in_loop;
                env->in_loop = 1;
                check_stmts(prog, env, s->then_block, expected_ret);
                env->in_loop = prev_loop;
                tenv_restore(env, m);
                break;
            }
            case STMT_IF: {
                TypeInfo ct = check_expr(prog, env, s->expr);
                if (ct.kind != TY_BOOL) {
                    fprintf(stderr, "type error line %d: if condition must be bool, got %s\n",
                            line, type_info_str(ct));
                    exit(1);
                }
                int m = tenv_mark(env);
                check_stmts(prog, env, s->then_block, expected_ret);
                tenv_restore(env, m);
                if (s->else_block) {
                    int em = tenv_mark(env);
                    check_stmts(prog, env, s->else_block, expected_ret);
                    tenv_restore(env, em);
                }
                break;
            }
            case STMT_WHILE: {
                TypeInfo ct = check_expr(prog, env, s->expr);
                if (ct.kind != TY_BOOL) {
                    fprintf(stderr, "type error line %d: while condition must be bool, got %s\n",
                            line, type_info_str(ct));
                    exit(1);
                }
                int m = tenv_mark(env);
                int prev_loop = env->in_loop;
                env->in_loop = 1;
                check_stmts(prog, env, s->then_block, expected_ret);
                env->in_loop = prev_loop;
                tenv_restore(env, m);
                break;
            }
            case STMT_BREAK:
            case STMT_CONTINUE:
                if (!env->in_loop) {
                    fprintf(stderr, "type error line %d: break/continue outside loop\n", line);
                    exit(1);
                }
                break;
            case STMT_RETURN: {
                TypeInfo rt = s->expr ? check_expr(prog, env, s->expr) : make_type(TY_VOID, TY_VOID, NULL);
                if (!type_eq(rt, expected_ret)) {
                    fprintf(stderr, "type error line %d: return expected %s, got %s\n",
                            line, type_info_str(expected_ret), type_info_str(rt));
                    exit(1);
                }
                break;
            }
            case STMT_PRINT:
                (void)check_expr(prog, env, s->expr);
                break;
            case STMT_EXPR:
                (void)check_expr(prog, env, s->expr);
                break;
        }
        s = s->next;
    }
}

typedef enum { VAL_INT, VAL_BOOL, VAL_STR, VAL_ARRAY, VAL_STRUCT, VAL_PTR } ValKind;
typedef struct Value Value;
struct Value {
    ValKind kind;
    long i_val;
    char *s_val;
    Value *items;
    int len;
    int cap;
    char *field_names[MAX_FIELDS];
    Value *field_vals;
    int field_count;
    Value *slot_ptr;
};

static Value val_int(long v) { Value r = {0}; r.kind = VAL_INT; r.i_val = v; return r; }
static Value val_bool(int b) { Value r = {0}; r.kind = VAL_BOOL; r.i_val = b ? 1 : 0; return r; }
static Value val_str(const char *s) {
    Value r = {0}; r.kind = VAL_STR; r.s_val = xstrdup_n(s, strlen(s)); return r;
}
static Value val_ptr(Value *slot) { Value r = {0}; r.kind = VAL_PTR; r.slot_ptr = slot; return r; }
static Value val_array(Value *elems, int len) {
    Value r = {0}; r.kind = VAL_ARRAY; r.len = len; r.cap = (len > 8) ? len * 2 : 8;
    r.items = (Value *)calloc((size_t)r.cap, sizeof(Value));
    if (!r.items) exit(1);
    for (int i = 0; i < len; i++) r.items[i] = elems[i];
    return r;
}
static void arr_push(Value *arr, Value item) {
    if (arr->kind != VAL_ARRAY) return;
    if (arr->len >= arr->cap) {
        int next_cap = (arr->cap > 0) ? arr->cap * 2 : 8;
        Value *grown = (Value *)realloc(arr->items, (size_t)next_cap * sizeof(Value));
        if (!grown) exit(1);
        arr->items = grown;
        arr->cap = next_cap;
    }
    arr->items[arr->len++] = item;
}
static Value arr_pop(Value *arr) {
    if (arr->kind != VAL_ARRAY || arr->len <= 0) {
        fprintf(stderr, "runtime error: pop from empty or non-array value\n");
        exit(1);
    }
    arr->len -= 1;
    return arr->items[arr->len];
}
static Value val_struct(char **names, Value *vals, int count) {
    Value r = {0}; r.kind = VAL_STRUCT; r.field_count = count;
    r.field_vals = (Value *)calloc((size_t)(count > 0 ? count : 1), sizeof(Value));
    if (!r.field_vals) exit(1);
    for (int i = 0; i < count; i++) {
        r.field_names[i] = xstrdup_n(names[i], strlen(names[i]));
        r.field_vals[i] = vals[i];
    }
    return r;
}

static int val_equal(Value a, Value b) {
    if (a.kind == VAL_STR && b.kind == VAL_STR) {
        return strcmp(a.s_val ? a.s_val : "", b.s_val ? b.s_val : "") == 0;
    }
    return a.i_val == b.i_val;
}

static long apply_compound_int(long cur, const char *op, long rhs) {
    if (strcmp(op, "=") == 0)  return rhs;
    if (strcmp(op, "+") == 0)  return cur + rhs;
    if (strcmp(op, "-") == 0)  return cur - rhs;
    if (strcmp(op, "*") == 0)  return cur * rhs;
    if (strcmp(op, "/") == 0)  return rhs != 0 ? (cur / rhs) : 0;
    if (strcmp(op, "%") == 0)  return rhs != 0 ? (cur % rhs) : 0;
    if (strcmp(op, "&") == 0)  return cur & rhs;
    if (strcmp(op, "|") == 0)  return cur | rhs;
    if (strcmp(op, "^") == 0)  return cur ^ rhs;
    return cur;
}

typedef struct { char *name; Value val; } Var;
typedef struct {
    Var vars[256];
    int count;
    int returned;
    int broken;
    int continued;
    Value ret_val;
} Env;

static Env g_consts = {0};

static int env_mark(const Env *e) { return e->count; }
static void env_restore(Env *e, int mark) { e->count = mark; }

static Value *env_find_opt(Env *e, const char *name) {
    for (int i = e->count - 1; i >= 0; i--) {
        if (strcmp(e->vars[i].name, name) == 0) return &e->vars[i].val;
    }
    return NULL;
}

static Value *env_slot(Env *e, const char *name) {
    Value *local = env_find_opt(e, name);
    if (local) return local;
    Value *glob = env_find_opt(&g_consts, name);
    if (glob) return glob;
    fprintf(stderr, "runtime error: undefined variable '%s'\n", name);
    exit(1);
}

static Value env_get(Env *e, const char *name) { return *env_slot(e, name); }

static void env_set(Env *e, const char *name, Value val) {
    for (int i = e->count - 1; i >= 0; i--) {
        if (strcmp(e->vars[i].name, name) == 0) { e->vars[i].val = val; return; }
    }
    if (e->count < 256) {
        e->vars[e->count].name = xstrdup_n(name, strlen(name));
        e->vars[e->count].val = val;
        e->count++;
    }
}

static void env_let(Env *e, const char *name, Value val) {
    if (e->count < 256) {
        e->vars[e->count].name = xstrdup_n(name, strlen(name));
        e->vars[e->count].val = val;
        e->count++;
    }
}

#define MMIO_SIM_CAP 256
typedef struct {
    uint64_t addr;
    uint32_t val;
    int used;
} MmioEntry;

static MmioEntry g_mmio_sim[MMIO_SIM_CAP];

static uint32_t mmio_sim_read(uint64_t addr) {
    for (int i = 0; i < MMIO_SIM_CAP; i++) {
        if (g_mmio_sim[i].used && g_mmio_sim[i].addr == addr) {
            return g_mmio_sim[i].val;
        }
    }
    return 0u;
}

static void mmio_sim_write(uint64_t addr, uint32_t val) {
    int free_idx = -1;
    for (int i = 0; i < MMIO_SIM_CAP; i++) {
        if (g_mmio_sim[i].used && g_mmio_sim[i].addr == addr) {
            g_mmio_sim[i].val = val;
            return;
        }
        if (!g_mmio_sim[i].used && free_idx < 0) {
            free_idx = i;
        }
    }
    if (free_idx >= 0) {
        g_mmio_sim[free_idx].addr = addr;
        g_mmio_sim[free_idx].val = val;
        g_mmio_sim[free_idx].used = 1;
    }
}

static Value eval_expr(const Program *prog, Env *env, const Expr *e);
static void eval_stmts(const Program *prog, Env *env, const Stmt *s);

static Value *eval_lval_slot(const Program *prog, Env *env, const Expr *lhs) {
    if (!lhs) { fprintf(stderr, "runtime error: null lvalue\n"); exit(1); }
    if (lhs->kind == EXPR_VAR) return env_slot(env, lhs->text);
    if (lhs->kind == EXPR_UNARY && strcmp(lhs->op, "*") == 0) {
        Value p = eval_expr(prog, env, lhs->left);
        if (p.kind != VAL_PTR || !p.slot_ptr) {
            fprintf(stderr, "runtime error: null or non-pointer dereference\n");
            exit(1);
        }
        return p.slot_ptr;
    }
    if (lhs->kind == EXPR_INDEX) {
        Value *base_slot = eval_lval_slot(prog, env, lhs->left);
        Value idx = eval_expr(prog, env, lhs->right);
        if (base_slot->kind != VAL_ARRAY || idx.i_val < 0 || idx.i_val >= base_slot->len) {
            fprintf(stderr, "runtime error: array index %ld out of bounds\n", idx.i_val);
            exit(1);
        }
        return &base_slot->items[idx.i_val];
    }
    if (lhs->kind == EXPR_FIELD) {
        Value *base_slot = eval_lval_slot(prog, env, lhs->left);
        if (base_slot->kind == VAL_PTR && base_slot->slot_ptr) base_slot = base_slot->slot_ptr;
        if (base_slot->kind == VAL_STRUCT) {
            for (int i = 0; i < base_slot->field_count; i++) {
                if (strcmp(base_slot->field_names[i], lhs->field) == 0) return &base_slot->field_vals[i];
            }
        }
        fprintf(stderr, "runtime error: struct field '%s' not found\n", lhs->field);
        exit(1);
    }
    fprintf(stderr, "runtime error: invalid lvalue\n");
    exit(1);
}

static void type_check_program(const Program *prog) {
    TypeEnv top_env = {0};
    for (int i = 0; i < prog->const_count; i++) {
        const ConstDecl *cd = &prog->consts[i];
        TypeInfo et = check_expr(prog, &top_env, cd->expr);
        TypeInfo dt = cd->has_type ? cd->type : et;
        if (!type_eq(et, dt)) {
            fprintf(stderr, "type error line %d: const '%s' expected %s, got %s\n",
                    cd->line, cd->name, type_info_str(dt), type_info_str(et));
            exit(1);
        }
        sym_add_ex(&top_env, cd->name, dt, 1);
        env_let(&g_consts, cd->name, eval_expr(prog, &g_consts, cd->expr));
    }
    for (int i = 0; i < prog->fn_count; i++) {
        const FnDecl *fn = &prog->fns[i];
        TypeEnv env = top_env;
        for (int p = 0; p < fn->param_count; p++) sym_add(&env, fn->params[p], fn->param_types[p]);
        check_stmts(prog, &env, fn->body, fn->ret_type);
    }
}

static Value call_fn(const Program *prog, const char *name, Value *arg_vals, int arg_count) {
    const FnDecl *fn = find_fn(prog, name, 0);
    Env fn_env = {0};
    for (int i = 0; i < fn->param_count && i < arg_count; i++) env_let(&fn_env, fn->params[i], arg_vals[i]);
    eval_stmts(prog, &fn_env, fn->body);
    return fn_env.returned ? fn_env.ret_val : val_int(0);
}

static Value call_method(const Program *prog, const FnDecl *fn, Value self_val,
                         Value *arg_vals, int arg_count) {
    Env fn_env = {0};
    if (fn->param_count > 0) env_let(&fn_env, fn->params[0], self_val);
    for (int i = 1; i < fn->param_count && (i - 1) < arg_count; i++) env_let(&fn_env, fn->params[i], arg_vals[i - 1]);
    eval_stmts(prog, &fn_env, fn->body);
    return fn_env.returned ? fn_env.ret_val : val_int(0);
}

static TypeInfo infer_expr_type_runtime(const Program *prog, const Expr *e) {
    if (!e) return make_type(TY_I32, TY_VOID, NULL);
    if (e->kind == EXPR_STRUCT_LIT) return make_type(TY_STRUCT, TY_VOID, e->text);
    if (e->kind == EXPR_ARRAY_LIT) {
        if (e->elem_count > 0) return make_array_type_info(infer_expr_type_runtime(prog, e->elems[0]));
        return make_type(TY_ARRAY, TY_I32, NULL);
    }
    if (e->kind == EXPR_STR) return make_type(TY_STR, TY_VOID, NULL);
    if (e->kind == EXPR_BOOL) return make_type(TY_BOOL, TY_VOID, NULL);
    (void)prog;
    return make_type(TY_I32, TY_VOID, NULL);
}

static const char *resolve_struct_for_val(const Program *prog, Value v) {
    Value *sv = (v.kind == VAL_PTR && v.slot_ptr) ? v.slot_ptr : &v;
    if (sv->kind != VAL_STRUCT) return NULL;
    for (int s = 0; s < prog->struct_count; s++) {
        const StructDecl *sd = &prog->structs[s];
        if (sd->field_count == sv->field_count) {
            int ok = 1;
            for (int i = 0; i < sd->field_count; i++) {
                if (strcmp(sd->fields[i].name, sv->field_names[i]) != 0) { ok = 0; break; }
            }
            if (ok) return sd->name;
        }
    }
    return NULL;
}

static Value eval_expr(const Program *prog, Env *env, const Expr *e) {
    if (!e) return val_int(0);
    if (e->kind == EXPR_INT) return val_int(parse_int_literal(e->text));
    if (e->kind == EXPR_BOOL) return val_bool(strcmp(e->text, "true") == 0);
    if (e->kind == EXPR_STR) {
        char *raw = unquote_str(e->text);
        Value v = val_str(raw);
        free(raw);
        return v;
    }
    if (e->kind == EXPR_VAR) return env_get(env, e->text);
    if (e->kind == EXPR_SIZEOF_TYPE) return val_int(sizeof_type_info_prog(prog, e->sizeof_type, e->line));
    if (e->kind == EXPR_SIZEOF_EXPR) {
        TypeInfo it = infer_expr_type_runtime(prog, e->left);
        return val_int(sizeof_type_info_prog(prog, it, e->line));
    }
    if (e->kind == EXPR_STRUCT_LIT) {
        const StructDecl *sd = find_struct(prog, e->text, e->line);
        char *fnames[MAX_FIELDS] = {0};
        Value fvals[MAX_FIELDS] = {0};
        for (int i = 0; i < sd->field_count; i++) {
            fnames[i] = sd->fields[i].name;
            fvals[i] = val_int(0);
        }
        for (int i = 0; i < e->init_field_count; i++) {
            for (int j = 0; j < sd->field_count; j++) {
                if (strcmp(e->field_names[i], sd->fields[j].name) == 0) {
                    fvals[j] = eval_expr(prog, env, e->field_vals[i]);
                }
            }
        }
        return val_struct(fnames, fvals, sd->field_count);
    }
    if (e->kind == EXPR_FIELD) {
        if (e->left && e->left->kind == EXPR_VAR) {
            const EnumDecl *ed = find_enum(prog, e->left->text);
            if (ed) return val_int(enum_variant_val(ed, e->field, e->line));
        }
        Value b = eval_expr(prog, env, e->left);
        if (b.kind == VAL_PTR && b.slot_ptr) b = *b.slot_ptr;
        if (b.kind == VAL_STRUCT) {
            for (int i = 0; i < b.field_count; i++) {
                if (strcmp(b.field_names[i], e->field) == 0) return b.field_vals[i];
            }
        }
        return val_int(0);
    }
    if (e->kind == EXPR_METHOD_CALL) {
        Value recv = eval_expr(prog, env, e->left);
        const char *sname = (e->left && e->left->kind == EXPR_STRUCT_LIT)
                          ? e->left->text
                          : resolve_struct_for_val(prog, recv);
        const FnDecl *fn = find_method(prog, sname ? sname : "", e->field, e->line);
        Value self_val = recv;
        if (fn->param_count > 0 && fn->param_types[0].kind == TY_PTR && recv.kind != VAL_PTR) {
            self_val = val_ptr(eval_lval_slot(prog, env, e->left));
        }
        Value vals[MAX_ARGS];
        for (int i = 0; i < e->arg_count; i++) vals[i] = eval_expr(prog, env, e->args[i]);
        return call_method(prog, fn, self_val, vals, e->arg_count);
    }
    if (e->kind == EXPR_ARRAY_LIT) {
        Value tmp[MAX_ELEMS];
        for (int i = 0; i < e->elem_count; i++) tmp[i] = eval_expr(prog, env, e->elems[i]);
        return val_array(tmp, e->elem_count);
    }
    if (e->kind == EXPR_INDEX) {
        Value target = eval_expr(prog, env, e->left);
        Value idx = eval_expr(prog, env, e->right);
        if (target.kind == VAL_STR) {
            const char *s = target.s_val ? target.s_val : "";
            long slen = (long)strlen(s);
            if (idx.i_val < 0 || idx.i_val >= slen) {
                fprintf(stderr, "runtime error: string index %ld out of bounds\n", idx.i_val);
                exit(1);
            }
            char ch[2] = { s[idx.i_val], '\0' };
            return val_str(ch);
        }
        if (target.kind != VAL_ARRAY || idx.i_val < 0 || idx.i_val >= target.len) {
            fprintf(stderr, "runtime error: array index %ld out of bounds\n", idx.i_val);
            exit(1);
        }
        return target.items[idx.i_val];
    }
    if (e->kind == EXPR_UNARY) {
        if (strcmp(e->op, "&") == 0 && e->left && e->left->kind == EXPR_VAR) {
            return val_ptr(env_slot(env, e->left->text));
        }
        if (strcmp(e->op, "*") == 0) {
            Value p = eval_expr(prog, env, e->left);
            if (p.kind != VAL_PTR || !p.slot_ptr) {
                fprintf(stderr, "runtime error: null or non-pointer dereference\n");
                exit(1);
            }
            return *p.slot_ptr;
        }
        Value o = eval_expr(prog, env, e->left);
        if (strcmp(e->op, "!") == 0) return val_bool(o.i_val == 0);
        if (strcmp(e->op, "-") == 0) return val_int(-o.i_val);
        if (strcmp(e->op, "~") == 0) return val_int(~o.i_val);
    }
    if (e->kind == EXPR_CALL) {
        if (strcmp(e->text, "assert") == 0 && e->arg_count == 1) {
            Value cond = eval_expr(prog, env, e->args[0]);
            if (cond.i_val == 0) {
                fprintf(stderr, "assertion failed at line %d\n", e->line);
                exit(1);
            }
            return val_int(0);
        }
        if (strcmp(e->text, "len") == 0 && e->arg_count == 1) {
            Value arg = eval_expr(prog, env, e->args[0]);
            if (arg.kind == VAL_ARRAY) return val_int(arg.len);
            if (arg.kind == VAL_STR) return val_int((long)strlen(arg.s_val ? arg.s_val : ""));
            return val_int(0);
        }
        if (strcmp(e->text, "str") == 0 && e->arg_count == 1) {
            Value arg = eval_expr(prog, env, e->args[0]);
            if (arg.kind == VAL_STR) return val_str(arg.s_val ? arg.s_val : "");
            if (arg.kind == VAL_BOOL) return val_str(arg.i_val ? "true" : "false");
            char buf[64];
            snprintf(buf, sizeof(buf), "%ld", arg.i_val);
            return val_str(buf);
        }
        if (strcmp(e->text, "push") == 0 && e->arg_count == 2) {
            if (e->args[0]->kind == EXPR_VAR) {
                Value *slot = env_slot(env, e->args[0]->text);
                Value item = eval_expr(prog, env, e->args[1]);
                arr_push(slot, item);
            }
            return val_int(0);
        }
        if (strcmp(e->text, "pop") == 0 && e->arg_count == 1) {
            if (e->args[0]->kind == EXPR_VAR) {
                Value *slot = env_slot(env, e->args[0]->text);
                return arr_pop(slot);
            }
            return val_int(0);
        }
        if (strcmp(e->text, "mmio_read_u32") == 0 && e->arg_count == 1) {
            Value addr = eval_expr(prog, env, e->args[0]);
            return val_int((long)mmio_sim_read((uint64_t)addr.i_val));
        }
        if (strcmp(e->text, "mmio_write_u32") == 0 && e->arg_count == 2) {
            Value addr = eval_expr(prog, env, e->args[0]);
            Value val = eval_expr(prog, env, e->args[1]);
            mmio_sim_write((uint64_t)addr.i_val, (uint32_t)val.i_val);
            return val_int(0);
        }
        Value vals[MAX_ARGS];
        for (int i = 0; i < e->arg_count; i++) vals[i] = eval_expr(prog, env, e->args[i]);
        return call_fn(prog, e->text, vals, e->arg_count);
    }
    if (e->kind == EXPR_BINARY) {
        if (strcmp(e->op, "&&") == 0) {
            Value l = eval_expr(prog, env, e->left);
            if (l.i_val == 0) return val_bool(0);
            Value r = eval_expr(prog, env, e->right);
            return val_bool(r.i_val != 0);
        }
        if (strcmp(e->op, "||") == 0) {
            Value l = eval_expr(prog, env, e->left);
            if (l.i_val != 0) return val_bool(1);
            Value r = eval_expr(prog, env, e->right);
            return val_bool(r.i_val != 0);
        }
        Value l = eval_expr(prog, env, e->left);
        Value r = eval_expr(prog, env, e->right);
        if (strcmp(e->op, "+") == 0) {
            if (l.kind == VAL_STR && r.kind == VAL_STR) {
                const char *a = l.s_val ? l.s_val : "";
                const char *b = r.s_val ? r.s_val : "";
                size_t la = strlen(a), lb = strlen(b);
                char *buf = (char *)malloc(la + lb + 1);
                if (!buf) exit(1);
                memcpy(buf, a, la);
                memcpy(buf + la, b, lb + 1);
                Value out = val_str(buf);
                free(buf);
                return out;
            }
            return val_int(l.i_val + r.i_val);
        }
        if (strcmp(e->op, "-") == 0) return val_int(l.i_val - r.i_val);
        if (strcmp(e->op, "*") == 0) return val_int(l.i_val * r.i_val);
        if (strcmp(e->op, "/") == 0) return val_int(r.i_val != 0 ? (l.i_val / r.i_val) : 0);
        if (strcmp(e->op, "%") == 0) return val_int(r.i_val != 0 ? (l.i_val % r.i_val) : 0);
        if (strcmp(e->op, "&") == 0) return val_int(l.i_val & r.i_val);
        if (strcmp(e->op, "|") == 0) return val_int(l.i_val | r.i_val);
        if (strcmp(e->op, "^") == 0) return val_int(l.i_val ^ r.i_val);
        if (strcmp(e->op, "<<") == 0) return val_int(l.i_val << r.i_val);
        if (strcmp(e->op, ">>") == 0) return val_int(l.i_val >> r.i_val);
        if (strcmp(e->op, "<") == 0) return val_bool(l.i_val < r.i_val);
        if (strcmp(e->op, ">") == 0) return val_bool(l.i_val > r.i_val);
        if (strcmp(e->op, "<=") == 0) return val_bool(l.i_val <= r.i_val);
        if (strcmp(e->op, ">=") == 0) return val_bool(l.i_val >= r.i_val);
        if (strcmp(e->op, "==") == 0) return val_bool(val_equal(l, r));
        if (strcmp(e->op, "!=") == 0) return val_bool(!val_equal(l, r));
    }
    if (e->kind == EXPR_CAST) {
        Value v = eval_expr(prog, env, e->left);
        long raw = v.i_val;
        if (e->cast_type.kind == TY_BOOL) return val_bool(raw != 0);
        if (e->cast_type.kind == TY_U8) return val_int((long)(uint8_t)raw);
        if (e->cast_type.kind == TY_U16) return val_int((long)(uint16_t)raw);
        if (e->cast_type.kind == TY_U32) return val_int((long)(uint32_t)raw);
        if (e->cast_type.kind == TY_U64 || e->cast_type.kind == TY_USIZE) return val_int((long)(uint64_t)raw);
        if (e->cast_type.kind == TY_I8) return val_int((long)(int8_t)raw);
        if (e->cast_type.kind == TY_I16) return val_int((long)(int16_t)raw);
        if (e->cast_type.kind == TY_I32) return val_int((long)(int32_t)raw);
        if (e->cast_type.kind == TY_I64) return val_int((long)(int64_t)raw);
        return v;
    }
    return val_int(0);
}

static void print_val(Value v) {
    if (v.kind == VAL_STR) printf("%s\n", v.s_val ? v.s_val : "");
    else if (v.kind == VAL_BOOL) printf("%s\n", v.i_val ? "true" : "false");
    else printf("%ld\n", v.i_val);
}

static void eval_stmts(const Program *prog, Env *env, const Stmt *s) {
    while (s && !env->returned && !env->broken && !env->continued) {
        switch (s->kind) {
            case STMT_LET: env_let(env, s->name, eval_expr(prog, env, s->expr)); break;
            case STMT_LVAL_ASSIGN: {
                Value *slot = eval_lval_slot(prog, env, s->expr);
                Value rhs = eval_expr(prog, env, s->rhs_expr);
                if (strcmp(s->op, "=") == 0) *slot = rhs;
                else slot->i_val = apply_compound_int(slot->i_val, s->op, rhs.i_val);
                break;
            }
            case STMT_SWITCH: {
                Value sv = eval_expr(prog, env, s->expr);
                int matched = 0;
                for (int i = 0; i < s->case_count; i++) {
                    Value cv = eval_expr(prog, env, s->cases[i].match_expr);
                    if (val_equal(sv, cv)) {
                        matched = 1;
                        int m = env_mark(env);
                        eval_stmts(prog, env, s->cases[i].body);
                        env_restore(env, m);
                        break;
                    }
                }
                if (!matched && s->default_block) {
                    int m = env_mark(env);
                    eval_stmts(prog, env, s->default_block);
                    env_restore(env, m);
                }
                break;
            }
            case STMT_FOR_RANGE: {
                long cur = eval_expr(prog, env, s->expr).i_val;
                long end = eval_expr(prog, env, s->range_end).i_val;
                int m = env_mark(env);
                env_let(env, s->name, val_int(cur));
                while (!env->returned && cur < end) {
                    env_set(env, s->name, val_int(cur));
                    eval_stmts(prog, env, s->then_block);
                    int was_break = env->broken;
                    env->broken = 0;
                    env->continued = 0;
                    if (was_break || env->returned) break;
                    cur++;
                }
                env_restore(env, m);
                break;
            }
            case STMT_FOR_EACH: {
                Value arr = eval_expr(prog, env, s->expr);
                if (arr.kind != VAL_ARRAY) { fprintf(stderr, "runtime error: for-in expected array\n"); exit(1); }
                int m = env_mark(env);
                Value init_v = (arr.len > 0) ? arr.items[0] : val_int(0);
                env_let(env, s->name, init_v);
                for (int idx = 0; !env->returned && idx < arr.len; idx++) {
                    env_set(env, s->name, arr.items[idx]);
                    eval_stmts(prog, env, s->then_block);
                    int was_break = env->broken;
                    env->broken = 0;
                    env->continued = 0;
                    if (was_break || env->returned) break;
                }
                env_restore(env, m);
                break;
            }
            case STMT_IF: {
                Value c = eval_expr(prog, env, s->expr);
                if (c.i_val != 0) {
                    int m = env_mark(env);
                    eval_stmts(prog, env, s->then_block);
                    env_restore(env, m);
                } else if (s->else_block) {
                    int em = env_mark(env);
                    eval_stmts(prog, env, s->else_block);
                    env_restore(env, em);
                }
                break;
            }
            case STMT_WHILE: {
                while (!env->returned && eval_expr(prog, env, s->expr).i_val != 0) {
                    int m = env_mark(env);
                    eval_stmts(prog, env, s->then_block);
                    env_restore(env, m);
                    int was_break = env->broken;
                    env->broken = 0;
                    env->continued = 0;
                    if (was_break || env->returned) break;
                }
                break;
            }
            case STMT_BREAK: env->broken = 1; return;
            case STMT_CONTINUE: env->continued = 1; return;
            case STMT_RETURN:
                env->ret_val = s->expr ? eval_expr(prog, env, s->expr) : val_int(0);
                env->returned = 1;
                return;
            case STMT_PRINT: print_val(eval_expr(prog, env, s->expr)); break;
            case STMT_EXPR: (void)eval_expr(prog, env, s->expr); break;
        }
        s = s->next;
    }
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static int already_imported(const Program *prog, const char *path) {
    for (int i = 0; i < prog->import_count; i++) {
        if (strcmp(prog->imported[i], path) == 0) return 1;
    }
    return 0;
}

static void parse_file_into_program(const char *path, Program *prog) {
    if (already_imported(prog, path)) return;
    if (prog->import_count < MAX_IMPORTS) prog->imported[prog->import_count++] = xstrdup_n(path, strlen(path));
    char *src = read_file(path);
    if (!src) exit(1);

    Parser p = {0};
    p.lex.src = src;
    p.lex.pos = 0;
    p.lex.line = 1;
    p.cur = next_token(&p.lex);

    while (p.cur.kind != TOK_EOF) {
        if (p.cur.kind == TOK_KW_IMPORT) {
            advance(&p);
            if (p.cur.kind != TOK_STR) {
                fprintf(stderr, "parse error line %d: expected string path after import\n", p.cur.line);
                exit(1);
            }
            char *inc_path = unquote_str(p.cur.lexeme);
            advance(&p);
            expect(&p, TOK_SEMI, "';'");
            parse_file_into_program(inc_path, prog);
            free(inc_path);
        } else if (p.cur.kind == TOK_KW_CONST) {
            if (prog->const_count >= MAX_CONSTS) { fprintf(stderr, "too many constants\n"); exit(1); }
            prog->consts[prog->const_count++] = parse_const(&p);
        } else if (p.cur.kind == TOK_KW_STRUCT) {
            if (prog->struct_count >= MAX_STRUCTS) { fprintf(stderr, "too many structs\n"); exit(1); }
            prog->structs[prog->struct_count++] = parse_struct(&p);
        } else if (p.cur.kind == TOK_KW_ENUM) {
            if (prog->enum_count >= MAX_ENUMS) { fprintf(stderr, "too many enums\n"); exit(1); }
            prog->enums[prog->enum_count++] = parse_enum(&p);
        } else {
            if (prog->fn_count >= MAX_FNS) { fprintf(stderr, "too many functions\n"); exit(1); }
            prog->fns[prog->fn_count++] = parse_fn(&p);
        }
    }

    free(p.cur.lexeme);
    free(src);
}

static void emit_c_type(FILE *out, TypeInfo t) {
    if (t.kind == TY_PTR) {
        if (t.pointee) { emit_c_type(out, *t.pointee); fputc('*', out); }
        else fputs("void*", out);
        return;
    }
    if (t.kind == TY_ARRAY) { emit_c_type(out, array_elem_type_info(t)); fputc('*', out); return; }
    if (t.kind == TY_STRUCT) {
        fprintf(out, "struct %s", t.struct_name[0] ? t.struct_name : "anon_struct");
        return;
    }
    switch (t.kind) {
        case TY_I8:    fputs("int8_t", out); break;
        case TY_I16:   fputs("int16_t", out); break;
        case TY_I32:   fputs("int32_t", out); break;
        case TY_I64:   fputs("int64_t", out); break;
        case TY_U8:    fputs("uint8_t", out); break;
        case TY_U16:   fputs("uint16_t", out); break;
        case TY_U32:   fputs("uint32_t", out); break;
        case TY_U64:   fputs("uint64_t", out); break;
        case TY_USIZE: fputs("size_t", out); break;
        case TY_BOOL:  fputs("int", out); break;
        case TY_STR:   fputs("const char*", out); break;
        case TY_VOID:  fputs("void", out); break;
        default:       fputs("int32_t", out); break;
    }
}

static TypeInfo emit_infer_type(const Program *prog, const TypeEnv *env, const Expr *e) {
    if (!e || !prog || !env) return make_type(TY_VOID, TY_VOID, NULL);
    if (e->kind == EXPR_INT) return make_type(TY_I32, TY_VOID, NULL);
    if (e->kind == EXPR_BOOL) return make_type(TY_BOOL, TY_VOID, NULL);
    if (e->kind == EXPR_STR) return make_type(TY_STR, TY_VOID, NULL);
    if (e->kind == EXPR_VAR && e->text) {
        for (int i = env->count - 1; i >= 0; i--) {
            if (env->syms[i].name && strcmp(env->syms[i].name, e->text) == 0) return env->syms[i].type;
        }
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_STRUCT_LIT && e->text) return make_type(TY_STRUCT, TY_VOID, e->text);
    if (e->kind == EXPR_ARRAY_LIT) {
        if (e->elem_count > 0 && e->elems[0]) return make_array_type_info(emit_infer_type(prog, env, e->elems[0]));
        return make_type(TY_ARRAY, TY_I32, NULL);
    }
    if (e->kind == EXPR_FIELD && e->left && e->field) {
        TypeInfo bt = emit_infer_type(prog, env, e->left);
        if (bt.kind == TY_STRUCT && bt.struct_name[0]) {
            const StructDecl *sd = find_struct(prog, bt.struct_name, e->line);
            return struct_field_type(sd, e->field, e->line);
        }
        if (bt.kind == TY_PTR && bt.pointee && bt.pointee->kind == TY_STRUCT && bt.pointee->struct_name[0]) {
            const StructDecl *sd = find_struct(prog, bt.pointee->struct_name, e->line);
            return struct_field_type(sd, e->field, e->line);
        }
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_INDEX && e->left) {
        TypeInfo at = emit_infer_type(prog, env, e->left);
        if (at.kind == TY_ARRAY) return array_elem_type_info(at);
        if (at.kind == TY_STR) return make_type(TY_STR, TY_VOID, NULL);
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_UNARY && e->left) {
        if (strcmp(e->op, "&") == 0) return make_ptr_type(emit_infer_type(prog, env, e->left));
        if (strcmp(e->op, "*") == 0) {
            TypeInfo pt = emit_infer_type(prog, env, e->left);
            if (pt.kind == TY_PTR && pt.pointee) return *pt.pointee;
        }
    }
    if (e->kind == EXPR_CALL && e->text) {
        for (int i = 0; i < prog->fn_count; i++) {
            if (!prog->fns[i].is_method && prog->fns[i].name && strcmp(prog->fns[i].name, e->text) == 0) {
                return prog->fns[i].ret_type;
            }
        }
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_METHOD_CALL && e->left && e->field) {
        TypeInfo rt = emit_infer_type(prog, env, e->left);
        const char *sname = NULL;
        if (rt.kind == TY_STRUCT) sname = rt.struct_name;
        else if (rt.kind == TY_PTR && rt.pointee && rt.pointee->kind == TY_STRUCT) sname = rt.pointee->struct_name;
        if (sname && sname[0]) {
            for (int i = 0; i < prog->fn_count; i++) {
                if (prog->fns[i].is_method &&
                    strcmp(prog->fns[i].owner_struct, sname) == 0 &&
                    strcmp(prog->fns[i].name, e->field) == 0) {
                    return prog->fns[i].ret_type;
                }
            }
        }
        return make_type(TY_I32, TY_VOID, NULL);
    }
    if (e->kind == EXPR_CAST) return e->cast_type;
    return make_type(TY_I32, TY_VOID, NULL);
}

static void emit_c_expr(FILE *out, const Program *prog, const TypeEnv *env, const Expr *e);
static void emit_c_stmts(FILE *out, const Program *prog, TypeEnv *env, const Stmt *s, int indent);

static void emit_indent(FILE *out, int indent) {
    for (int i = 0; i < indent; i++) fputs("    ", out);
}

static void emit_c_expr(FILE *out, const Program *prog, const TypeEnv *env, const Expr *e) {
    if (!e) { fputs("0", out); return; }
    switch (e->kind) {
        case EXPR_INT: fputs(e->text, out); break;
        case EXPR_BOOL: fputs(strcmp(e->text, "true") == 0 ? "1" : "0", out); break;
        case EXPR_STR: fputs(e->text, out); break;
        case EXPR_VAR: fputs(e->text, out); break;
        case EXPR_CAST: {
            fputs("((", out);
            emit_c_type(out, e->cast_type);
            fputs(")(", out);
            emit_c_expr(out, prog, env, e->left);
            fputs("))", out);
            break;
        }
        case EXPR_STRUCT_LIT: {
            fprintf(out, "(struct %s){ ", e->text);
            for (int i = 0; i < e->init_field_count; i++) {
                if (i > 0) fputs(", ", out);
                fprintf(out, ".%s = ", e->field_names[i]);
                emit_c_expr(out, prog, env, e->field_vals[i]);
            }
            fputs(" }", out);
            break;
        }
        case EXPR_FIELD: {
            if (e->left && e->left->kind == EXPR_VAR) {
                const EnumDecl *ed = find_enum(prog, e->left->text);
                if (ed) { fprintf(out, "%ld", enum_variant_val(ed, e->field, e->line)); break; }
            }
            TypeInfo bt = emit_infer_type(prog, env, e->left);
            int is_ptr_recv = (bt.kind == TY_PTR);
            fputc('(', out);
            emit_c_expr(out, prog, env, e->left);
            fprintf(out, ")%s%s", is_ptr_recv ? "->" : ".", e->field);
            break;
        }
        case EXPR_INDEX:
            fputc('(', out);
            emit_c_expr(out, prog, env, e->left);
            fputs(")[", out);
            emit_c_expr(out, prog, env, e->right);
            fputc(']', out);
            break;
        case EXPR_SIZEOF_TYPE:
            fputs("((int32_t)sizeof(", out);
            emit_c_type(out, e->sizeof_type);
            fputs("))", out);
            break;
        case EXPR_SIZEOF_EXPR:
            fputs("((int32_t)sizeof(", out);
            emit_c_expr(out, prog, env, e->left);
            fputs("))", out);
            break;
        case EXPR_UNARY:
            fprintf(out, "(%s(", e->op);
            emit_c_expr(out, prog, env, e->left);
            fputs("))", out);
            break;
        case EXPR_BINARY:
            fputc('(', out);
            emit_c_expr(out, prog, env, e->left);
            fprintf(out, " %s ", e->op);
            emit_c_expr(out, prog, env, e->right);
            fputc(')', out);
            break;
        case EXPR_CALL:
            if (strcmp(e->text, "assert") == 0 && e->arg_count == 1) {
                fputs("do { if (!(", out);
                emit_c_expr(out, prog, env, e->args[0]);
                fprintf(out, ")) { fprintf(stderr, \"assertion failed at line %d\\n\"); exit(1); } } while (0)", e->line);
                break;
            }
            if (strcmp(e->text, "mmio_read_u32") == 0 && e->arg_count == 1) {
                fputs("(*(volatile uint32_t *)(uintptr_t)(", out);
                emit_c_expr(out, prog, env, e->args[0]);
                fputs("))", out);
                break;
            }
            if (strcmp(e->text, "mmio_write_u32") == 0 && e->arg_count == 2) {
                fputs("(*(volatile uint32_t *)(uintptr_t)(", out);
                emit_c_expr(out, prog, env, e->args[0]);
                fputs(") = (uint32_t)(", out);
                emit_c_expr(out, prog, env, e->args[1]);
                fputs("))", out);
                break;
            }
            fprintf(out, "%s(", e->text);
            for (int i = 0; i < e->arg_count; i++) {
                if (i > 0) fputs(", ", out);
                emit_c_expr(out, prog, env, e->args[i]);
            }
            fputc(')', out);
            break;
        case EXPR_METHOD_CALL: {
            const char *sname = (e->left && e->left->kind == EXPR_STRUCT_LIT) ? e->left->text : NULL;
            if (!sname) {
                for (int s = 0; s < prog->struct_count; s++) {
                    for (int f = 0; f < prog->fn_count; f++) {
                        if (prog->fns[f].is_method &&
                            strcmp(prog->fns[f].owner_struct, prog->structs[s].name) == 0 &&
                            strcmp(prog->fns[f].name, e->field) == 0) {
                            sname = prog->structs[s].name;
                            break;
                        }
                    }
                    if (sname) break;
                }
            }
            const FnDecl *mfn = find_method(prog, sname ? sname : "", e->field, e->line);
            int wants_ptr = (mfn->param_count > 0 && mfn->param_types[0].kind == TY_PTR);
            fprintf(out, "%s_%s(", mfn->owner_struct, mfn->name);
            if (wants_ptr) {
                fputs("&(", out);
                emit_c_expr(out, prog, env, e->left);
                fputc(')', out);
            } else {
                emit_c_expr(out, prog, env, e->left);
            }
            for (int i = 0; i < e->arg_count; i++) {
                fputs(", ", out);
                emit_c_expr(out, prog, env, e->args[i]);
            }
            fputc(')', out);
            break;
        }
        case EXPR_ARRAY_LIT: {
            TypeInfo et = (e->elem_count > 0 && e->elems[0])
                        ? emit_infer_type(prog, env, e->elems[0])
                        : make_type(TY_I32, TY_VOID, NULL);
            fputs("(", out);
            emit_c_type(out, et);
            fputs("[]){ ", out);
            for (int i = 0; i < e->elem_count; i++) {
                if (i > 0) fputs(", ", out);
                emit_c_expr(out, prog, env, e->elems[i]);
            }
            fputs(" }", out);
            break;
        }


        default: fputs("0", out); break;
    }
}

static void emit_c_stmts(FILE *out, const Program *prog, TypeEnv *env, const Stmt *s, int indent) {
    while (s) {
        emit_indent(out, indent);
        switch (s->kind) {
            case STMT_LET: {
                TypeInfo lt = s->has_declared_type ? s->declared_type : emit_infer_type(prog, env, s->expr);
                emit_c_type(out, lt);
                fprintf(out, " %s = ", s->name);
                emit_c_expr(out, prog, env, s->expr);
                fputs(";\n", out);
                sym_add(env, s->name, lt);
                break;
            }
            case STMT_LVAL_ASSIGN:
                emit_c_expr(out, prog, env, s->expr);
                if (strcmp(s->op, "=") == 0) fputs(" = ", out);
                else fprintf(out, " %s= ", s->op);
                emit_c_expr(out, prog, env, s->rhs_expr);
                fputs(";\n", out);
                break;
            case STMT_IF:
                fputs("if (", out);
                emit_c_expr(out, prog, env, s->expr);
                fputs(") {\n", out);
                emit_c_stmts(out, prog, env, s->then_block, indent + 1);
                emit_indent(out, indent);
                fputs("}", out);
                if (s->else_block) {
                    fputs(" else {\n", out);
                    emit_c_stmts(out, prog, env, s->else_block, indent + 1);
                    emit_indent(out, indent);
                    fputs("}", out);
                }
                fputs("\n", out);
                break;
            case STMT_WHILE:
                fputs("while (", out);
                emit_c_expr(out, prog, env, s->expr);
                fputs(") {\n", out);
                emit_c_stmts(out, prog, env, s->then_block, indent + 1);
                emit_indent(out, indent);
                fputs("}\n", out);
                break;
            case STMT_FOR_RANGE:
                fputs("for (int32_t ", out);
                fprintf(out, "%s = ", s->name);
                emit_c_expr(out, prog, env, s->expr);
                fprintf(out, "; %s < ", s->name);
                emit_c_expr(out, prog, env, s->range_end);
                fprintf(out, "; %s++) {\n", s->name);
                emit_c_stmts(out, prog, env, s->then_block, indent + 1);
                emit_indent(out, indent);
                fputs("}\n", out);
                break;
            case STMT_BREAK: fputs("break;\n", out); break;
            case STMT_CONTINUE: fputs("continue;\n", out); break;
            case STMT_RETURN:
                fputs("return", out);
                if (s->expr) { fputc(' ', out); emit_c_expr(out, prog, env, s->expr); }
                fputs(";\n", out);
                break;
            case STMT_PRINT:
                fputs("printf(\"%lld\\n\", (long long)(", out);
                emit_c_expr(out, prog, env, s->expr);
                fputs("));\n", out);
                break;
            case STMT_EXPR:
                emit_c_expr(out, prog, env, s->expr);
                fputs(";\n", out);
                break;
            default: fputs("/* stmt */\n", out); break;
        }
        s = s->next;
    }
}

static void emit_c_program(FILE *out, const Program *prog) {
    fputs("#include <stdint.h>\n#include <stddef.h>\n#include <stdio.h>\n#include <stdlib.h>\n\n", out);
    for (int i = 0; i < prog->struct_count; i++) {
        const StructDecl *sd = &prog->structs[i];
        fprintf(out, "struct __attribute__((packed)) %s {\n", sd->name);
        for (int f = 0; f < sd->field_count; f++) {
            fputs("    ", out);
            emit_c_type(out, sd->fields[f].type);
            fprintf(out, " %s;\n", sd->fields[f].name);
        }
        fputs("};\n\n", out);
    }
    for (int i = 0; i < prog->const_count; i++) {
        const ConstDecl *cd = &prog->consts[i];
        fputs("static const ", out);
        emit_c_type(out, cd->has_type ? cd->type : infer_expr_type_runtime(prog, cd->expr));
        fprintf(out, " %s = ", cd->name);
        TypeEnv c_env = {0};
        emit_c_expr(out, prog, &c_env, cd->expr);
        fputs(";\n", out);
    }
    if (prog->const_count > 0) fputc('\n', out);
    for (int i = 0; i < prog->fn_count; i++) {
        const FnDecl *fn = &prog->fns[i];
        emit_c_type(out, fn->ret_type);
        if (fn->is_method) fprintf(out, " %s_%s(", fn->owner_struct, fn->name);
        else fprintf(out, " %s(", fn->name);
        for (int p = 0; p < fn->param_count; p++) {
            if (p > 0) fputs(", ", out);
            emit_c_type(out, fn->param_types[p]);
            fprintf(out, " %s", fn->params[p]);
        }
        fputs(") {\n", out);
        TypeEnv fn_env = {0};
        for (int p = 0; p < fn->param_count; p++) sym_add(&fn_env, fn->params[p], fn->param_types[p]);
        emit_c_stmts(out, prog, &fn_env, fn->body, 1);
        fputs("}\n\n", out);
    }
}

int main(int argc, char **argv) {
    int emit_c = 0;
    const char *path = "stratanium/batch9.strat";
    const char *out_path = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--emit-c") == 0) emit_c = 1;
        else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) out_path = argv[++i];
        else path = argv[i];
    }
    Program prog = {0};
    parse_file_into_program(path, &prog);

    type_check_program(&prog);
    if (emit_c) {
        FILE *out = out_path ? fopen(out_path, "wb") : stdout;
        if (!out) { perror(out_path); return 1; }
        emit_c_program(out, &prog);
        if (out_path) fclose(out);
        return 0;
    }
    Value exit_val = call_fn(&prog, "main", NULL, 0);
    printf("exit=%ld\n", exit_val.i_val);
    return 0;
}
