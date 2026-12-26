// expect: exit 3
// [basic.lookup.argdep]/1: an unqualified name in a call whose ordinary lookup finds nothing is also
// looked up in the namespaces associated with its arguments (the example of /1, cut to what runs)
namespace N {
  struct S { int v = 3; };
  int f(S s) { return s.v; }
}
int main() { N::S s; return f(s); }
