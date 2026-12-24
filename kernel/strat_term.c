#include <stdint.h>
#include "../include/strat_term.h"
#include "../include/terminal.h"

#define STRAT_LINE_MAX    128
#define STRAT_SCRIPT_MAX  1024
#define STRAT_VARS_MAX    32
#define STRAT_NAME_MAX    24

typedef struct {
    char name[STRAT_NAME_MAX];
    int64_t val;
    int used;
} StratVar;

static int s_active = 0;
static char s_line[STRAT_LINE_MAX];
static int s_line_len = 0;
static char s_script[STRAT_SCRIPT_MAX];
static int s_script_len = 0;
static StratVar s_vars[STRAT_VARS_MAX];

static int st_eq(const char *a, const char *b) {
    while (*a && (*a == *b)) { a++; b++; }
    return *a == '\0' && *b == '\0';
}

static int st_starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (*s++ != *prefix++) return 0;
    }
    return 1;
}

static int st_is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int st_is_digit(char c) {
    return c >= '0' && c <= '9';
}

static int st_is_alnum(char c) {
    return st_is_alpha(c) || st_is_digit(c);
}

static void st_print_i64(int64_t v) {
    char buf[32];
    int idx = 0;
    uint64_t uv;

    if (v < 0) {
        terminal_print("-");
        uv = (uint64_t)(-(v + 1)) + 1ULL;
    } else {
        uv = (uint64_t)v;
    }

    if (uv == 0) {
        terminal_print("0");
        return;
    }
    while (uv > 0 && idx < 30) {
        buf[idx++] = (char)('0' + (uv % 10ULL));
        uv /= 10ULL;
    }
    while (idx > 0) {
        char out[2] = { buf[--idx], '\0' };
        terminal_print(out);
    }
}

static int st_find_var(const char *name) {
    for (int i = 0; i < STRAT_VARS_MAX; i++) {
        if (s_vars[i].used && st_eq(s_vars[i].name, name)) return i;
    }
    return -1;
}

static void st_set_var(const char *name, int64_t val) {
    int idx = st_find_var(name);
    if (idx < 0) {
        for (int i = 0; i < STRAT_VARS_MAX; i++) {
            if (!s_vars[i].used) { idx = i; break; }
        }
    }
    if (idx < 0) {
        terminal_print("strat error: variable table full\n");
        return;
    }
    int k = 0;
    while (name[k] && k < STRAT_NAME_MAX - 1) {
        s_vars[idx].name[k] = name[k];
        k++;
    }
    s_vars[idx].name[k] = '\0';
    s_vars[idx].val = val;
    s_vars[idx].used = 1;
}

typedef struct {
    const char *p;
    int err;
} ExprCtx;

static void skip_ws(ExprCtx *c) {
    while (*c->p == ' ' || *c->p == '\t') c->p++;
}

static int64_t parse_expr(ExprCtx *c);

static int64_t parse_primary(ExprCtx *c) {
    skip_ws(c);
    if (*c->p == '(') {
        c->p++;
        int64_t v = parse_expr(c);
        skip_ws(c);
        if (*c->p == ')') c->p++;
        else c->err = 1;
        return v;
    }
    if (st_is_digit(*c->p)) {
        int64_t v = 0;
        while (st_is_digit(*c->p)) {
            v = v * 10 + (*c->p - '0');
            c->p++;
        }
        return v;
    }
    if (st_is_alpha(*c->p)) {
        char ident[STRAT_NAME_MAX];
        int n = 0;
        while (st_is_alnum(*c->p)) {
            if (n < STRAT_NAME_MAX - 1) ident[n++] = *c->p;
            c->p++;
        }
        ident[n] = '\0';
        if (st_eq(ident, "true")) return 1;
        if (st_eq(ident, "false")) return 0;
        int idx = st_find_var(ident);
        if (idx < 0) {
            terminal_print("strat error: unknown variable '");
            terminal_print(ident);
            terminal_print("'\n");
            c->err = 1;
            return 0;
        }
        return s_vars[idx].val;
    }
    if (*c->p != '\0' && *c->p != '\n' && *c->p != ';') {
        c->err = 1;
    }
    return 0;
}

static int64_t parse_unary(ExprCtx *c) {
    skip_ws(c);
    if (*c->p == '-') { c->p++; return -parse_unary(c); }
    if (*c->p == '+') { c->p++; return parse_unary(c); }
    if (*c->p == '!') { c->p++; return !parse_unary(c); }
    return parse_primary(c);
}

static int64_t parse_mul(ExprCtx *c) {
    int64_t left = parse_unary(c);
    while (!c->err) {
        skip_ws(c);
        char op = *c->p;
        if (op == '*' || op == '/' || op == '%') {
            c->p++;
            int64_t right = parse_unary(c);
            if (op == '*') left = left * right;
            else if (op == '/') {
                if (right == 0) { terminal_print("strat error: division by zero\n"); c->err = 1; return 0; }
                left = left / right;
            } else {
                if (right == 0) { terminal_print("strat error: modulo by zero\n"); c->err = 1; return 0; }
                left = left % right;
            }
        } else {
            break;
        }
    }
    return left;
}

static int64_t parse_add(ExprCtx *c) {
    int64_t left = parse_mul(c);
    while (!c->err) {
        skip_ws(c);
        char op = *c->p;
        if (op == '+' || op == '-') {
            c->p++;
            int64_t right = parse_mul(c);
            left = (op == '+') ? (left + right) : (left - right);
        } else {
            break;
        }
    }
    return left;
}

static int64_t parse_cmp(ExprCtx *c) {
    int64_t left = parse_add(c);
    while (!c->err) {
        skip_ws(c);
        if (c->p[0] == '=' && c->p[1] == '=') { c->p += 2; left = (left == parse_add(c)) ? 1 : 0; }
        else if (c->p[0] == '!' && c->p[1] == '=') { c->p += 2; left = (left != parse_add(c)) ? 1 : 0; }
        else if (c->p[0] == '<' && c->p[1] == '=') { c->p += 2; left = (left <= parse_add(c)) ? 1 : 0; }
        else if (c->p[0] == '>' && c->p[1] == '=') { c->p += 2; left = (left >= parse_add(c)) ? 1 : 0; }
        else if (c->p[0] == '<') { c->p += 1; left = (left < parse_add(c)) ? 1 : 0; }
        else if (c->p[0] == '>') { c->p += 1; left = (left > parse_add(c)) ? 1 : 0; }
        else break;
    }
    return left;
}

static int64_t parse_expr(ExprCtx *c) {
    return parse_cmp(c);
}

static void eval_single_stmt(const char *stmt) {
    const char *p = stmt;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p == '\0' || *p == '#') return;

    if (st_starts_with(p, "let ") || st_starts_with(p, "let\t")) {
        p += 3;
        while (*p == ' ' || *p == '\t') p++;
        char name[STRAT_NAME_MAX];
        int n = 0;
        while (st_is_alnum(*p)) {
            if (n < STRAT_NAME_MAX - 1) name[n++] = *p;
            p++;
        }
        name[n] = '\0';
        while (*p == ' ' || *p == '\t') p++;
        if (n == 0 || *p != '=') {
            terminal_print("strat error: expected 'let <name> = <expr>'\n");
            return;
        }
        p++;
        ExprCtx ctx = { p, 0 };
        int64_t val = parse_expr(&ctx);
        if (ctx.err) {
            terminal_print("strat error: invalid expression\n");
            return;
        }
        st_set_var(name, val);
        return;
    }

    if (st_starts_with(p, "print ") || st_starts_with(p, "print(") || st_starts_with(p, "print\t")) {
        p += 5;
        ExprCtx ctx = { p, 0 };
        int64_t val = parse_expr(&ctx);
        if (ctx.err) {
            terminal_print("strat error: invalid print expression\n");
            return;
        }
        st_print_i64(val);
        terminal_print("\n");
        return;
    }

    const char *scan = p;
    if (st_is_alpha(*scan)) {
        char name[STRAT_NAME_MAX];
        int n = 0;
        while (st_is_alnum(*scan)) {
            if (n < STRAT_NAME_MAX - 1) name[n++] = *scan;
            scan++;
        }
        name[n] = '\0';
        const char *after_name = scan;
        while (*scan == ' ' || *scan == '\t') scan++;
        if (*scan == '=' && scan[1] != '=') {
            scan++;
            ExprCtx ctx = { scan, 0 };
            int64_t val = parse_expr(&ctx);
            if (ctx.err) {
                terminal_print("strat error: invalid assignment\n");
                return;
            }
            st_set_var(name, val);
            return;
        }
        p = after_name - n;
    }

    ExprCtx ctx = { p, 0 };
    int64_t val = parse_expr(&ctx);
    if (ctx.err) {
        terminal_print("strat error: syntax error\n");
        return;
    }
    st_print_i64(val);
    terminal_print("\n");
}

static void eval_source_buffer(const char *src) {
    char stmt[STRAT_LINE_MAX];
    int idx = 0;
    for (int i = 0; ; i++) {
        char ch = src[i];
        if (ch == '\n' || ch == ';' || ch == '\0') {
            stmt[idx] = '\0';
            if (idx > 0) eval_single_stmt(stmt);
            idx = 0;
            if (ch == '\0') break;
        } else if (idx < STRAT_LINE_MAX - 1) {
            stmt[idx++] = ch;
        }
    }
}

static void append_to_script(const char *line) {
    int i = 0;
    while (line[i] && s_script_len < STRAT_SCRIPT_MAX - 2) {
        s_script[s_script_len++] = line[i++];
    }
    if (s_script_len < STRAT_SCRIPT_MAX - 1) {
        s_script[s_script_len++] = '\n';
    }
    s_script[s_script_len] = '\0';
}

static void print_prompt(void) {
    terminal_print("strat> ");
}

int strat_term_is_active(void) {
    return s_active;
}

void strat_term_enter(void) {
    s_active = 1;
    s_line_len = 0;
    s_line[0] = '\0';
    terminal_print("\n=== STRATANIUM KERNEL TERMINAL ===\n");
    terminal_print("Type expressions/statements, or use :help, :run, :buf, :vars, :exit\n");
    print_prompt();
}

void strat_term_exit(void) {
    s_active = 0;
    s_line_len = 0;
    s_line[0] = '\0';
    terminal_print("Exited Stratanium terminal.\n");
}

static void handle_meta_command(const char *line) {
    if (st_eq(line, ":exit") || st_eq(line, ":quit")) {
        strat_term_exit();
    } else if (st_eq(line, ":help")) {
        terminal_print(":help   - show commands\n");
        terminal_print(":vars   - list defined variables\n");
        terminal_print(":buf    - print buffered script\n");
        terminal_print(":run    - execute buffered script\n");
        terminal_print(":reset  - clear script buffer & variables\n");
        terminal_print(":exit   - return to STRATA C:\\>\n");
        terminal_print("Tip: prefix a line with '+' to append to script buffer\n");
    } else if (st_eq(line, ":vars")) {
        int any = 0;
        for (int i = 0; i < STRAT_VARS_MAX; i++) {
            if (s_vars[i].used) {
                terminal_print("  ");
                terminal_print(s_vars[i].name);
                terminal_print(" = ");
                st_print_i64(s_vars[i].val);
                terminal_print("\n");
                any = 1;
            }
        }
        if (!any) terminal_print("  (no variables)\n");
    } else if (st_eq(line, ":buf")) {
        if (s_script_len == 0) terminal_print("  (empty buffer)\n");
        else terminal_print(s_script);
    } else if (st_eq(line, ":run")) {
        eval_source_buffer(s_script);
    } else if (st_eq(line, ":reset")) {
        s_script_len = 0;
        s_script[0] = '\0';
        for (int i = 0; i < STRAT_VARS_MAX; i++) s_vars[i].used = 0;
        terminal_print("Reset script buffer and variables.\n");
    } else {
        terminal_print("Unknown command: ");
        terminal_print(line);
        terminal_print(" (try :help)\n");
    }
}

void strat_term_handle_char(char c) {
    if (c == '\n' || c == '\r') {
        terminal_print("\n");
        s_line[s_line_len] = '\0';
        if (s_line[0] == ':') {
            handle_meta_command(s_line);
        } else if (s_line[0] == '+') {
            append_to_script(s_line + 1);
            terminal_print("buffered.\n");
        } else if (s_line_len > 0) {
            eval_single_stmt(s_line);
        }
        s_line_len = 0;
        s_line[0] = '\0';
        if (s_active) print_prompt();
    } else if (c == '\b' || c == 127) {
        if (s_line_len > 0) {
            s_line_len--;
            s_line[s_line_len] = '\0';
            terminal_print("\b \b");
        }
    } else {
        if (s_line_len < STRAT_LINE_MAX - 1) {
            s_line[s_line_len++] = c;
            s_line[s_line_len] = '\0';
            char s[2] = { c, '\0' };
            terminal_print(s);
        }
    }
}
