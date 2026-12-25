// expect: exit 21
// [over.ics.rank]/3.2.1: the Lvalue Transformation (array-to-pointer, [conv.array]) is excluded, so
// an array of int converts to int* by the identity, better than to const int*; a string literal is an
// array of const char
int f(int*) { return 1; }
int f(const int*) { return 2; }
int g(const char*) { return 20; }
int g(bool) { return 30; }
int main() {
  int a[3] = {1, 2, 3};
  return f(a) + g("abc");
}
