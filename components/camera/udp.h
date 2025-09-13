#ifndef _UDP_H_
#define _UDP_H_

#include "stdint.h"


int start_udp(char* ip, uint16_t port);
void stop_udp();

#endif