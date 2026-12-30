// expect: exit 0
// [basic.lval]/11, [conv.qual]/2 (S70): an object of type int* read and written through a glvalue of type const int* (similar)
int main() {
  int i = 4, j = 5;
  int* p = &i;
  const int** q = static_cast<const int**>(static_cast<void*>(&p));
  bool r1 = **q == 4;
  *q = &j;
  bool r2 = p == &j;
  return r1 && r2 ? 0 : 1;
}
