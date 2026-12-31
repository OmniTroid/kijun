// expect: exit 0
// [basic.lval]/11, [basic.fundamental]/10 (S80; DESIGN.md component 1: bool has unsigned char's representation, false 0, true 1):
// the byte of a bool read through unsigned char
int main() {
  bool t = true, f = false;
  unsigned char a = *static_cast<unsigned char*>(static_cast<void*>(&t));
  unsigned char b = *static_cast<unsigned char*>(static_cast<void*>(&f));
  return a == 1 && b == 0 ? 0 : 1;
}
