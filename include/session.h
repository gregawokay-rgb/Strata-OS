#ifndef STRATA_SESSION_H
#define STRATA_SESSION_H

typedef enum {
    STRATA_ROLE_USER = 0,
    STRATA_ROLE_ADMIN = 1,
    STRATA_ROLE_ROOT = 2
} UserRole;

typedef struct {
    int uid;
    char username[32];
    char pin[16];
    UserRole role;
} StrataUser;

typedef struct {
    int locked;
    int uid;
    UserRole role;
    int selected_user_idx;
    char active_user[32];
    char pin_code[16];
    char entered_pin[16];
    int pin_len;
    char status_msg[64];
    char last_denied_msg[64];
} SessionState;

extern SessionState strata_session;

void session_init(void);
void session_lock(void);
void session_unlock_force(void);
int session_is_locked(void);
void session_handle_key(char c);
void session_handle_click(int mx, int my);
void session_draw_overlay(void);

int session_user_count(void);
const StrataUser *session_get_user(int index);
int session_select_user(int index);
UserRole session_get_role(void);
const char *session_role_name(UserRole role);
int session_has_role(UserRole required_role);
void session_deny(const char *action_desc);

#endif
