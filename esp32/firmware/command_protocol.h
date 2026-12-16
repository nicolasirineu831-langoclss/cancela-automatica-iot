#pragma once
#include <stdint.h>
#include <string.h>

inline bool validRequestId(const char* id) {
  if (!id) return false;
  const size_t n = strlen(id);
  if (n < 8 || n > 40) return false;
  for (size_t i=0;i<n;i++) {
    const char c=id[i];
    if (!((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_')) return false;
  }
  return true;
}
inline bool validCommand(const char* c) {
  return c && (!strcmp(c,"OPEN")||!strcmp(c,"CLOSE")||!strcmp(c,"AUTO")||!strcmp(c,"MANUAL"));
}
inline bool recentCommand(int64_t issued, int64_t now) {
  // Tempo de atividade da placa: independe do NTP e do relógio do navegador.
  return now>=0 && issued>=0 && issued>=now-30 && issued<=now+10;
}
inline bool sameSession(const char* received,const char* expected) {
  return received && expected && *received && !strcmp(received,expected);
}
