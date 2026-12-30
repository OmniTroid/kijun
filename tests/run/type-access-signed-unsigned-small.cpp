// expect: exit 0
// [basic.lval]/11, [basic.fundamental]/2, /3 (S70): short and unsigned short, signed char and unsigned char, long long and unsigned
// long long, read, written and incremented through the corresponding type
int main() {
  short s = -2;
  unsigned short* ps = static_cast<unsigned short*>(static_cast<void*>(&s));
  bool r1 = *ps == 65534;
  ++*ps;
  bool r2 = s == -1;
  *ps += 2;
  bool r3 = s == 1;
  unsigned char uc = 200;
  signed char* pc = static_cast<signed char*>(static_cast<void*>(&uc));
  bool r4 = *pc == -56;
  *pc = -1;
  bool r5 = uc == 255;
  long long ll = -1;
  unsigned long long* pl = static_cast<unsigned long long*>(static_cast<void*>(&ll));
  bool r6 = *pl == 18446744073709551615ull;
  return r1 && r2 && r3 && r4 && r5 && r6 ? 0 : 1;
}
