// expect: exit 0
// [expr.static.cast]/12, [expr.new] (S75): the start of an array new-expression's array of unsigned char of sizeof(int) bytes
// is aligned for int, so the pointer converted from void* is not unspecified (before S75 the array's start was taken to be
// aligned to 1 byte only, a stop)
int main() {
  unsigned char* b = new unsigned char[sizeof(int)];
  void* v = b;
  int* p = static_cast<int*>(v);
  bool same = static_cast<void*>(p) == v;
  delete[] b;
  return same ? 0 : 1;
}
