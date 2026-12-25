// expect: exit 12
// [over.ics.rank]/3.2.1: the identity is a proper subsequence of a qualification conversion, so
// int* to int* beats int* to const int*; a const int* converts only to const int*
int f(int*) { return 1; }
int f(const int*) { return 2; }
int main() {
  int i = 0;
  const int* q = &i;
  return f(&i) * 10 + f(q);
}
