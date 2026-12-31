// expect: undefined
// [basic.indet]/2, [basic.lval]/11 (S80): a byte of an int with an indeterminate value read through char, which is signed (not an
// unsigned ordinary character type), produces an indeterminate value
int main() {
  int* p = new int;
  char c = *static_cast<char*>(static_cast<void*>(p));
  delete p;
  return c;
}
