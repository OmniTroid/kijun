// expect: exit 3
// [basic.lookup.elab]/1: `struct S` after the data member S hides the class finds the class.
struct S { int v; };
struct H {
  int S;
  struct S s;
};
int main() { H h{1, {2}}; return h.S + h.s.v; }
