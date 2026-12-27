// expect: exit 1
// [expr.const.cast]/6: int** to const int** casts away constness (no qualification conversion converts int** to
// const int**, [conv.qual]/3), so in C-style notation it is a const_cast (/3); before S42 called ill-formed, a bug
// of earlier steps. And const int* const* to int**
int x = 1;
int main() {
  int* p = &x;
  int** q = &p;
  const int** z = (const int**)q;
  const int* const* pp = q;
  int** back = (int**)pp;
  return z == (const int**)back ? **back : 0;
}
