// expect: exit 7
// [class.name]/2, note, the second example made a program: `struct s;` in a block hides the global class
// with a new one, which `s*` names and the block defines; the last `struct s;` is a redeclaration
struct s { int a; };
int g() {
  struct s;
  s* p;
  struct s { char* p; int b; };
  struct s;
  s t = {nullptr, 7};
  p = &t;
  return p->b;
}
int main() { return g(); }
