// expect: exit 0
// [basic.lval]/11, [basic.indet]/1, /2 (S80, S72): a byte of an int with an indeterminate value (dynamic storage duration) read
// through unsigned char to initialize an unsigned char: an indeterminate value of unsigned char type, carried
int main() {
  int* p = new int;
  unsigned char c = *static_cast<unsigned char*>(static_cast<void*>(p));
  unsigned char d = c;
  (void)d;
  delete p;
  return 0;
}
