// expect: exit 0
// [basic.lval]/11, [intro.object]/13 (S80, S68): byte 0 of an int implicitly created at the start of storage operator new returned,
// read through unsigned char after the int was written
int main() {
  int* q = static_cast<int*>(operator new(sizeof(int)));
  *q = 0x0201;
  unsigned char c = *static_cast<unsigned char*>(static_cast<void*>(q));
  operator delete(q);
  return c == 1 ? 0 : 1;
}
