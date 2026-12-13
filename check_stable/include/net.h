#ifndef NET_H
#define NET_H

void net_stack_init(void);
int net_is_initialized(void);
void net_handle_packet(unsigned char* packet_data, unsigned int length);

#endif
