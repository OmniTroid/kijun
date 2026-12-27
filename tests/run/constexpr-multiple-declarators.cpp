// expect: exit 2
// [dcl.constexpr]/6, [dcl.decl.general]: constexpr applies to each init-declarator, later ones reading earlier ones
constexpr int a = 1, b = a + 1, c[2] = {a, b};
enum E { e = c[1] };
int main() { return e; }
