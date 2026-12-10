#ifndef HTTP_H
#define HTTP_H

#define HTTP_DEFAULT_PORT 80
#define HTTP_DEFAULT_USER_AGENT "StrataOS"
#define HTTP_DEFAULT_DATE_HOST "wttr.in"
#define HTTP_DEFAULT_DATE_PATH "/?format=3"
#define HTTP_DEFAULT_PLACE_HOST "ip-api.com"
#define HTTP_DEFAULT_PLACE_PATH "/line/?fields=city,country"

int http_get_request_ex(const char *host, int port, const char *path,
                        const char *user_agent, char *out_buf, int max_len);
int http_get_request(const char *host, const char *path, char *out_buf, int max_len);
int http_fetch_live_date_and_place_ex(const char *date_host, const char *date_path,
                                      const char *place_host, const char *place_path,
                                      const char *user_agent, int port,
                                      char *date_buf, int date_max,
                                      char *place_buf, int place_max);
int http_fetch_live_date_and_place(char *date_buf, int date_max, char *place_buf, int place_max);

#endif
