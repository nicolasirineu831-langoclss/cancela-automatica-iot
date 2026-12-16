#include "../esp32/firmware/command_protocol.h"
#include <cassert>
#include <cstdio>
int main(){
 assert(validCommand("OPEN")&&validCommand("AUTO")&&validCommand("MANUAL")&&validCommand("CLOSE"));
 assert(!validCommand("ABRIR")&&!validCommand("OPEN NOW"));
 assert(validRequestId("12345678-1234-5678-9012-123456789012"));
 assert(!validRequestId("123")&&!validRequestId("12345678\""));
 assert(recentCommand(100,100)&&recentCommand(70,100)&&!recentCommand(69,100));
 assert(recentCommand(110,100)&&!recentCommand(111,100));
 assert(recentCommand(0,5)&&!recentCommand(-1,5));
 assert(sameSession("1234-1","1234-1")&&!sameSession("1234-1","1234-2"));
 puts("OK: validação de comandos, ID, sessão e prazo sem NTP.");
}
