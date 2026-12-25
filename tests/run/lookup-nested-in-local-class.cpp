// expect: exit 7
// [class.nest], [basic.lookup.qual]: a class nested in a local class is named by a qualified name in
// the block after the local class.
int main() {
  struct L { struct N { int v; }; typedef int T; };
  L::N n{6};
  L::T t = 1;
  return n.v + t;
}
