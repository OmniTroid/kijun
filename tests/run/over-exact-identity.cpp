// expect: exit 7
// [over.ics.rank]/4: the identity is an Exact Match, which beats every conversion; an lvalue-to-rvalue
// conversion is an Lvalue Transformation of Exact Match rank ([over.ics.scs]/3)
int f(int) { return 1; }
int f(double) { return 2; }
int f(char) { return 4; }
int main() {
  int i = 3;
  double d = 1.0;
  char c = 'x';
  return f(i) + f(d) + f(c);
}
