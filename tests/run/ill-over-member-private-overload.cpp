// expect: ill-formed
// [over.match.general]/4 (note), [class.access.general]/4: access is checked on the function overload
// resolution selects: f(int) is selected for x.f(1), and it is private.
class X {
  int f(int) { return 1; }
public:
  int f(double) { return 2; }
};
int main() { X x; return x.f(1); }
