// expect: exit 0
// [namespace.udecl]/1, /2 (note): a using-declaration at block scope binds x to N::x (before S26 not in
// the reference yet)
namespace N { int x = 2; }
int main() {
  using N::x;
  return x - 2;
}
