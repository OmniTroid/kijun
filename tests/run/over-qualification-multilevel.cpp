// expect: exit 3
// [conv.qual]/3: int** converts to const int* const*, const being added at every level above the
// one that changes; a reference to const int* const binds to an int* lvalue directly
// ([dcl.init.ref]/4, /5.1)
int main() {
  int i = 3;
  int* p = &i;
  int** pp = &p;
  const int* const* q = pp;
  const int* const& r = p;
  return **q + *r - 3;
}
