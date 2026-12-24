#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    TOK_EOF = 0,
    TOK_IDENT,
    TOK_INT,
    TOK_STR,
    TOK_KW_FN,
    TOK_KW_LET,
    TOK_KW_IF,
    TOK_KW_ELIF,
    TOK_KW_ELSE,
    TOK_KW_WHILE,
    TOK_KW_FOR,
    TOK_KW_IN,
    TOK_KW_RETURN,
    TOK_KW_PRINT,
    TOK_KW_TRUE,
    TOK_KW_FALSE,
    TOK_ARROW,
    TOK_DOTDOT,
    TOK_COLON,
    TOK_SEMI,
    TOK_COMMA,
    TOK_DOT,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_ASSIGN,
    TOK_EQ,
    TOK_NEQ,
    TOK_LT,
    TOK_GT,
    TOK_LE,
    TOK_GE,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH
} TokenKind;

typedef struct {
    TokenKind kind;
    char *lexeme;
    int line;
} Token;

typedef struct {
    const char *src;
    size_t pos;
    int line;
} Lexer;

static char *xstrdup_n(const char *s, size_t n) {
    char *p = (char *)malloc(n + 1);
    if (!p) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static Token make_token(TokenKind kind, const char *start, size_t len, int line) {
    Token t;
    t.kind = kind;
    t.lexeme = xstrdup_n(start, len);
    t.line = line;
    return t;
}

static TokenKind ident_kind(const char *s, size_t len) {
    struct { const char *kw; TokenKind kind; } kws[] = {
        {"fn", TOK_KW_FN}, {"let", TOK_KW_LET}, {"if", TOK_KW_IF},
        {"elif", TOK_KW_ELIF}, {"else", TOK_KW_ELSE}, {"while", TOK_KW_WHILE},
        {"for", TOK_KW_FOR}, {"in", TOK_KW_IN}, {"return", TOK_KW_RETURN},
        {"print", TOK_KW_PRINT}, {"true", TOK_KW_TRUE}, {"false", TOK_KW_FALSE},
    };
    for (size_t i = 0; i < sizeof(kws) / sizeof(kws[0]); i++) {
        if (strlen(kws[i].kw) == len && memcmp(kws[i].kw, s, len) == 0) {
            return kws[i].kind;
        }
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
        while (isdigit((unsigned char)cur[len])) len++;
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
    if (cur[0] == '.' && cur[1] == '.') { l->pos += 2; return make_token(TOK_DOTDOT, "..", 2, line); }
    if (cur[0] == '-' && cur[1] == '>') { l->pos += 2; return make_token(TOK_ARROW, "->", 2, line); }
    if (cur[0] == '=' && cur[1] == '=') { l->pos += 2; return make_token(TOK_EQ, "==", 2, line); }
    if (cur[0] == '!' && cur[1] == '=') { l->pos += 2; return make_token(TOK_NEQ, "!=", 2, line); }
    if (cur[0] == '<' && cur[1] == '=') { l->pos += 2; return make_token(TOK_LE, "<=", 2, line); }
    if (cur[0] == '>' && cur[1] == '=') { l->pos += 2; return make_token(TOK_GE, ">=", 2, line); }

    l->pos += 1;
    switch (*cur) {
        case ':': return make_token(TOK_COLON, ":", 1, line);
        case ';': return make_token(TOK_SEMI, ";", 1, line);
        case ',': return make_token(TOK_COMMA, ",", 1, line);
        case '.': return make_token(TOK_DOT, ".", 1, line);
        case '(': return make_token(TOK_LPAREN, "(", 1, line);
        case ')': return make_token(TOK_RPAREN, ")", 1, line);
        case '{': return make_token(TOK_LBRACE, "{", 1, line);
        case '}': return make_token(TOK_RBRACE, "}", 1, line);
        case '=': return make_token(TOK_ASSIGN, "=", 1, line);
        case '<': return make_token(TOK_LT, "<", 1, line);
        case '>': return make_token(TOK_GT, ">", 1, line);
        case '+': return make_token(TOK_PLUS, "+", 1, line);
        case '-': return make_token(TOK_MINUS, "-", 1, line);
        case '*': return make_token(TOK_STAR, "*", 1, line);
        case '/': return make_token(TOK_SLASH, "/", 1, line);
        default:  return make_token(TOK_IDENT, cur, 1, line);
    }
}

typedef struct Expr Expr;
typedef struct Stmt Stmt;

typedef enum {
    EXPR_INT,
    EXPR_BOOL,
    EXPR_STR,
    EXPR_VAR,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL,
    EXPR_FIELD
} ExprKind;

struct Expr {
    ExprKind kind;
    char *text;
    char op[4];
    Expr *left;
    Expr *right;
    Expr **args;
    int arg_count;
};

typedef enum {
    STMT_LET,
    STMT_ASSIGN,
    STMT_IF,
    STMT_ELIF,
    STMT_WHILE,
    STMT_FOR,
    STMT_RETURN,
    STMT_PRINT,
    STMT_EXPR
} StmtKind;

struct Stmt {
    StmtKind kind;
    char *name;
    char *type_name;
    Expr *target;
    Expr *expr;
    Expr *range_end;
    Stmt **then_body;
    int then_count;
    Stmt **else_body;
    int else_count;
    Stmt *next;
};

typedef struct {
    char *name;
    char *type_name;
} Param;

typedef struct {
    char *name;
    Param *params;
    int param_count;
    char *ret_type;
    Stmt *body;
} FnDecl;

typedef struct {
    Lexer lex;
    Token cur;
} Parser;

static void advance(Parser *p) {
    free(p->cur.lexeme);
    p->cur = next_token(&p->lex);
}

static int match(Parser *p, TokenKind k) {
    if (p->cur.kind == k) {
        advance(p);
        return 1;
    }
    return 0;
}

static void expect(Parser *p, TokenKind k, const char *msg) {
    if (p->cur.kind != k) {
        fprintf(stderr, "parse error at line %d: expected %s, got '%s'\n",
                p->cur.line, msg, p->cur.lexeme);
        exit(1);
    }
    advance(p);
}

static Expr *new_expr(ExprKind k) {
    Expr *e = (Expr *)calloc(1, sizeof(Expr));
    if (!e) exit(1);
    e->kind = k;
    return e;
}

static Stmt *new_stmt(StmtKind k) {
    Stmt *s = (Stmt *)calloc(1, sizeof(Stmt));
    if (!s) exit(1);
    s->kind = k;
    return s;
}

static Expr *parse_expr(Parser *p);
static Stmt *parse_stmt(Parser *p);
static Stmt *parse_block(Parser *p);

static Stmt *parse_if_chain(Parser *p, StmtKind head_kind) {
    Stmt *s = new_stmt(head_kind);
    s->expr = parse_expr(p);
    Stmt *b = parse_block(p);
    s->then_body = (Stmt **)malloc(sizeof(Stmt *));
    if (!s->then_body) exit(1);
    s->then_body[0] = b;
    s->then_count = 1;

    if (match(p, TOK_KW_ELIF)) {
        Stmt *next_branch = parse_if_chain(p, STMT_ELIF);
        s->else_body = (Stmt **)malloc(sizeof(Stmt *));
        if (!s->else_body) exit(1);
        s->else_body[0] = next_branch;
        s->else_count = 1;
    } else if (match(p, TOK_KW_ELSE)) {
        Stmt *eb = parse_block(p);
        s->else_body = (Stmt **)malloc(sizeof(Stmt *));
        if (!s->else_body) exit(1);
        s->else_body[0] = eb;
        s->else_count = 1;
    }
    return s;
}

static Expr *parse_postfix(Parser *p, Expr *base) {
    Expr *cur = base;
    for (;;) {
        if (match(p, TOK_LPAREN)) {
            Expr *call = new_expr(EXPR_CALL);
            call->left = cur;
            int cap = 0;
            if (p->cur.kind != TOK_RPAREN) {
                do {
                    if (call->arg_count == cap) {
                        cap = cap ? cap * 2 : 4;
                        call->args = (Expr **)realloc(call->args, (size_t)cap * sizeof(Expr *));
                        if (!call->args) exit(1);
                    }
                    call->args[call->arg_count++] = parse_expr(p);
                } while (match(p, TOK_COMMA));
            }
            expect(p, TOK_RPAREN, "')'");
            cur = call;
        } else if (match(p, TOK_DOT)) {
            if (p->cur.kind != TOK_IDENT) {
                fprintf(stderr, "parse error at line %d: expected field name after '.'\n", p->cur.line);
                exit(1);
            }
            Expr *fld = new_expr(EXPR_FIELD);
            fld->left = cur;
            fld->text = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
            advance(p);
            cur = fld;
        } else {
            break;
        }
    }
    return cur;
}

static Expr *parse_primary(Parser *p) {
    Expr *e = NULL;
    if (p->cur.kind == TOK_MINUS) {
        advance(p);
        e = new_expr(EXPR_UNARY);
        snprintf(e->op, sizeof(e->op), "-");
        e->left = parse_primary(p);
        return parse_postfix(p, e);
    }
    if (p->cur.kind == TOK_INT) {
        e = new_expr(EXPR_INT);
        e->text = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        return parse_postfix(p, e);
    }
    if (p->cur.kind == TOK_KW_TRUE || p->cur.kind == TOK_KW_FALSE) {
        e = new_expr(EXPR_BOOL);
        e->text = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        return parse_postfix(p, e);
    }
    if (p->cur.kind == TOK_STR) {
        e = new_expr(EXPR_STR);
        e->text = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        return parse_postfix(p, e);
    }
    if (p->cur.kind == TOK_IDENT) {
        e = new_expr(EXPR_VAR);
        e->text = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        return parse_postfix(p, e);
    }
    if (match(p, TOK_LPAREN)) {
        Expr *inner = parse_expr(p);
        expect(p, TOK_RPAREN, "')'");
        return parse_postfix(p, inner);
    }
    fprintf(stderr, "parse error at line %d: unexpected token '%s' in expression\n",
            p->cur.line, p->cur.lexeme);
    exit(1);
}

static Expr *parse_mul(Parser *p) {
    Expr *left = parse_primary(p);
    while (p->cur.kind == TOK_STAR || p->cur.kind == TOK_SLASH) {
        Expr *bin = new_expr(EXPR_BINARY);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_primary(p);
        left = bin;
    }
    return left;
}

static Expr *parse_add(Parser *p) {
    Expr *left = parse_mul(p);
    while (p->cur.kind == TOK_PLUS || p->cur.kind == TOK_MINUS) {
        Expr *bin = new_expr(EXPR_BINARY);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_mul(p);
        left = bin;
    }
    return left;
}

static Expr *parse_cmp(Parser *p) {
    Expr *left = parse_add(p);
    while (p->cur.kind == TOK_LT || p->cur.kind == TOK_GT ||
           p->cur.kind == TOK_LE || p->cur.kind == TOK_GE ||
           p->cur.kind == TOK_EQ || p->cur.kind == TOK_NEQ) {
        Expr *bin = new_expr(EXPR_BINARY);
        snprintf(bin->op, sizeof(bin->op), "%s", p->cur.lexeme);
        advance(p);
        bin->left = left;
        bin->right = parse_add(p);
        left = bin;
    }
    return left;
}

static Expr *parse_expr(Parser *p) {
    return parse_cmp(p);
}

static Stmt *parse_block(Parser *p) {
    expect(p, TOK_LBRACE, "'{'");
    Stmt *head = NULL, *tail = NULL;
    while (p->cur.kind != TOK_RBRACE && p->cur.kind != TOK_EOF) {
        Stmt *s = parse_stmt(p);
        if (!head) head = tail = s;
        else { tail->next = s; tail = s; }
    }
    expect(p, TOK_RBRACE, "'}'");
    return head;
}

static Stmt *parse_stmt(Parser *p) {
    if (match(p, TOK_KW_LET)) {
        Stmt *s = new_stmt(STMT_LET);
        if (p->cur.kind != TOK_IDENT) {
            fprintf(stderr, "parse error at line %d: expected identifier after let\n", p->cur.line);
            exit(1);
        }
        s->name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        if (match(p, TOK_COLON)) {
            if (p->cur.kind != TOK_IDENT) {
                fprintf(stderr, "parse error at line %d: expected type name\n", p->cur.line);
                exit(1);
            }
            s->type_name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
            advance(p);
        }
        expect(p, TOK_ASSIGN, "'='");
        s->expr = parse_expr(p);
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    if (match(p, TOK_KW_IF)) {
        return parse_if_chain(p, STMT_IF);
    }
    if (match(p, TOK_KW_WHILE)) {
        Stmt *s = new_stmt(STMT_WHILE);
        s->expr = parse_expr(p);
        Stmt *b = parse_block(p);
        s->then_body = (Stmt **)malloc(sizeof(Stmt *));
        if (!s->then_body) exit(1);
        s->then_body[0] = b;
        s->then_count = 1;
        return s;
    }
    if (match(p, TOK_KW_FOR)) {
        Stmt *s = new_stmt(STMT_FOR);
        if (p->cur.kind != TOK_IDENT) {
            fprintf(stderr, "parse error at line %d: expected loop variable after for\n", p->cur.line);
            exit(1);
        }
        s->name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        expect(p, TOK_KW_IN, "'in'");
        s->expr = parse_expr(p);
        expect(p, TOK_DOTDOT, "'..'");
        s->range_end = parse_expr(p);
        Stmt *b = parse_block(p);
        s->then_body = (Stmt **)malloc(sizeof(Stmt *));
        if (!s->then_body) exit(1);
        s->then_body[0] = b;
        s->then_count = 1;
        return s;
    }
    if (match(p, TOK_KW_RETURN)) {
        Stmt *s = new_stmt(STMT_RETURN);
        if (p->cur.kind != TOK_SEMI) s->expr = parse_expr(p);
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    if (match(p, TOK_KW_PRINT)) {
        Stmt *s = new_stmt(STMT_PRINT);
        expect(p, TOK_LPAREN, "'('");
        s->expr = parse_expr(p);
        expect(p, TOK_RPAREN, "')'");
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    if (p->cur.kind == TOK_IDENT) {
        Expr *base = new_expr(EXPR_VAR);
        base->text = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
        Expr *lhs = parse_postfix(p, base);
        if (match(p, TOK_ASSIGN)) {
            Stmt *s = new_stmt(STMT_ASSIGN);
            s->target = lhs;
            if (lhs->kind == EXPR_VAR) {
                s->name = xstrdup_n(lhs->text, strlen(lhs->text));
            }
            s->expr = parse_expr(p);
            expect(p, TOK_SEMI, "';'");
            return s;
        }
        Stmt *s = new_stmt(STMT_EXPR);
        s->expr = lhs;
        expect(p, TOK_SEMI, "';'");
        return s;
    }
    fprintf(stderr, "parse error at line %d: unexpected token '%s'\n", p->cur.line, p->cur.lexeme);
    exit(1);
}

static FnDecl parse_fn(Parser *p) {
    expect(p, TOK_KW_FN, "'fn'");
    if (p->cur.kind != TOK_IDENT) {
        fprintf(stderr, "parse error at line %d: expected function name\n", p->cur.line);
        exit(1);
    }
    FnDecl fn = {0};
    fn.name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
    advance(p);
    expect(p, TOK_LPAREN, "'('");
    int cap = 0;
    if (p->cur.kind != TOK_RPAREN) {
        do {
            if (p->cur.kind != TOK_IDENT) {
                fprintf(stderr, "parse error at line %d: expected parameter name\n", p->cur.line);
                exit(1);
            }
            if (fn.param_count == cap) {
                cap = cap ? cap * 2 : 4;
                fn.params = (Param *)realloc(fn.params, (size_t)cap * sizeof(Param));
                if (!fn.params) exit(1);
            }
            Param param = {0};
            param.name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
            advance(p);
            if (match(p, TOK_COLON)) {
                if (p->cur.kind != TOK_IDENT) {
                    fprintf(stderr, "parse error at line %d: expected parameter type\n", p->cur.line);
                    exit(1);
                }
                param.type_name = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
                advance(p);
            }
            fn.params[fn.param_count++] = param;
        } while (match(p, TOK_COMMA));
    }
    expect(p, TOK_RPAREN, "')'");
    if (match(p, TOK_ARROW)) {
        if (p->cur.kind != TOK_IDENT) {
            fprintf(stderr, "parse error at line %d: expected return type\n", p->cur.line);
            exit(1);
        }
        fn.ret_type = xstrdup_n(p->cur.lexeme, strlen(p->cur.lexeme));
        advance(p);
    }
    fn.body = parse_block(p);
    return fn;
}

static void print_expr(const Expr *e) {
    if (!e) return;
    switch (e->kind) {
        case EXPR_UNARY:
            printf("(%s", e->op);
            print_expr(e->left);
            printf(")");
            break;
        case EXPR_BINARY:
            printf("(%s ", e->op);
            print_expr(e->left);
            printf(" ");
            print_expr(e->right);
            printf(")");
            break;
        case EXPR_CALL:
            printf("Call(");
            print_expr(e->left);
            for (int i = 0; i < e->arg_count; i++) {
                printf(", ");
                print_expr(e->args[i]);
            }
            printf(")");
            break;
        case EXPR_FIELD:
            printf("Field(");
            print_expr(e->left);
            printf(".%s)", e->text ? e->text : "?");
            break;
        default:
            printf("%s", e->text ? e->text : "?");
            break;
    }
}

static void print_stmts(const Stmt *s, int indent) {
    while (s) {
        for (int i = 0; i < indent; i++) printf("  ");
        switch (s->kind) {
            case STMT_LET:
                printf("Let(%s%s%s = ", s->name, s->type_name ? ": " : "", s->type_name ? s->type_name : "");
                print_expr(s->expr);
                printf(")\n");
                break;
            case STMT_ASSIGN:
                printf("Assign(");
                if (s->target) print_expr(s->target);
                else printf("%s", s->name ? s->name : "?");
                printf(" = ");
                print_expr(s->expr);
                printf(")\n");
                break;
            case STMT_IF:
            case STMT_ELIF:
                printf("%s(", (s->kind == STMT_ELIF) ? "Elif" : "If");
                print_expr(s->expr);
                printf(")\n");
                if (s->then_count > 0) print_stmts(s->then_body[0], indent + 1);
                if (s->else_count > 0) {
                    if (s->else_body[0] && s->else_body[0]->kind == STMT_ELIF) {
                        print_stmts(s->else_body[0], indent);
                    } else {
                        for (int i = 0; i < indent; i++) printf("  ");
                        printf("Else\n");
                        print_stmts(s->else_body[0], indent + 1);
                    }
                }
                break;
            case STMT_WHILE:
                printf("While(");
                print_expr(s->expr);
                printf(")\n");
                if (s->then_count > 0) print_stmts(s->then_body[0], indent + 1);
                break;
            case STMT_FOR:
                printf("For(%s in ", s->name ? s->name : "?");
                print_expr(s->expr);
                printf("..");
                print_expr(s->range_end);
                printf(")\n");
                if (s->then_count > 0) print_stmts(s->then_body[0], indent + 1);
                break;
            case STMT_RETURN:
                printf("Return(");
                print_expr(s->expr);
                printf(")\n");
                break;
            case STMT_PRINT:
                printf("Print(");
                print_expr(s->expr);
                printf(")\n");
                break;
            case STMT_EXPR:
                printf("Expr(");
                print_expr(s->expr);
                printf(")\n");
                break;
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

int main(int argc, char **argv) {
    const char *path = (argc > 1) ? argv[1] : "stratanium/hello.strat";
    char *src = read_file(path);
    if (!src) return 1;

    Parser p = {0};
    p.lex.src = src;
    p.lex.pos = 0;
    p.lex.line = 1;
    p.cur = next_token(&p.lex);

    FnDecl fn = parse_fn(&p);
    printf("Fn %s(", fn.name);
    for (int i = 0; i < fn.param_count; i++) {
        if (i > 0) printf(", ");
        printf("%s%s%s", fn.params[i].name,
               fn.params[i].type_name ? ": " : "",
               fn.params[i].type_name ? fn.params[i].type_name : "");
    }
    printf(") -> %s\n", fn.ret_type ? fn.ret_type : "void");
    print_stmts(fn.body, 1);

    for (int i = 0; i < fn.param_count; i++) {
        free(fn.params[i].name);
        free(fn.params[i].type_name);
    }
    free(fn.params);
    free(fn.name);
    free(fn.ret_type);
    free(p.cur.lexeme);
    free(src);
    return 0;
}
