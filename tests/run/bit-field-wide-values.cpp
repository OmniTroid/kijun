// expect: exit 0
// [class.bit]/1, /4, [expr.assign]/4 (S82): a bit-field wider than its type holds the values of its type, its extra bits padding
// bits: a value its type can represent compares equal after a store, one it cannot is converted to the type first ([expr.assign]/3,
// [conv.integral]/3: modulo 2^N for the unsigned type and, implementation-defined, for the signed one before C++20's wording, now
// the value congruent modulo 2^N); [conv.prom]/5: it promotes by the values of its type (MODEL.md 14's S82 [I])
enum class EU : unsigned char { a = 1, b = 255 };
struct S { int x : 40; unsigned u : 40; unsigned char uc : 12; short s : 20; long l : 70; bool b : 9; EU e : 12;
           unsigned short us : 20; signed char sc : 9; };
int f(int) { return 1; } int f(unsigned) { return 2; } int f(long) { return 3; } int f(unsigned long) { return 4; }
int main() {
  S s{};
  s.x = -1; if (s.x != -1) return 1;
  s.x = 300; if (s.x != 300) return 2;
  s.x = 2147483647; if (s.x != 2147483647) return 3;
  s.x = -2147483647 - 1; if (s.x != -2147483647 - 1) return 4;
  s.x = 5000000000L; if (s.x != 705032704) return 5;
  s.u = -1; if (s.u != 4294967295u) return 6;
  s.uc = 300; if (s.uc != 44) return 7;
  s.uc = 255; if (s.uc != 255) return 8;
  s.s = 70000; if (s.s != 4464) return 9;
  s.s = -32768; if (s.s != -32768) return 10;
  s.l = -5; if (s.l != -5) return 11;
  s.l = 9223372036854775807L; if (s.l != 9223372036854775807L) return 12;
  s.b = true; if (!s.b) return 13;
  s.e = EU::b; if (s.e != EU::b) return 14;
  s.us = 65535; if (s.us != 65535) return 15;
  s.sc = -128; if (s.sc != -128) return 16;
  if (f(s.x) != 1 || f(s.x + 0) != 1 || f(+s.x) != 1 || f(s.u + 0) != 2 || f(+s.u) != 2 || f(+s.uc) != 1 || f(+s.s) != 1
      || f(+s.l) != 3 || f(+s.us) != 1 || f(+s.b) != 1 || f(+s.sc) != 1) return 17;
  if (sizeof(s.x + 0) != 4 || sizeof(s.u + 0) != 4 || sizeof(+s.l) != 8 || sizeof(+s.us) != 4) return 18;
  if (!(s.us - 65536 < 0)) return 19;
  s.x = -1; ++s.x; s.x += 1;
  if (s.x != 1) return 20;
  S t{-5, 7, 200, -1, 3, true, EU::a, 1, 100};
  if (t.x != -5 || t.u != 7 || t.uc != 200 || t.s != -1 || t.l != 3 || !t.b || t.e != EU::a || t.us != 1 || t.sc != 100) return 21;
  S c = t; if (c.x != -5 || c.uc != 200) return 22;
  return 0;
}
