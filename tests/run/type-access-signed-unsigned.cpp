// expect: exit 0
// [basic.lval]/11, [basic.fundamental]/2, /3 (S70; before, the value was read unconverted, so -1 read through unsigned int was not
// 4294967295): an object is type-accessible through the unsigned or signed type corresponding to its type, and the value read or
// written is the one with the same representation, congruent modulo 2^N
int main() {
  int x = -1;
  unsigned* px = static_cast<unsigned*>(static_cast<void*>(&x));
  bool r1 = *px == 4294967295u;
  *px = 2147483648u;
  bool r2 = x == -2147483647 - 1;
  unsigned u = 4294967295u;
  int* pu = static_cast<int*>(static_cast<void*>(&u));
  bool r3 = *pu == -1;
  *pu = -2;
  bool r4 = u == 4294967294u;
  int m = 2147483647;
  bool r5 = *static_cast<unsigned*>(static_cast<void*>(&m)) == 2147483647u;
  return r1 && r2 && r3 && r4 && r5 ? 0 : 1;
}
