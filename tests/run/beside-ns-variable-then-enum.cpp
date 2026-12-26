// expect: exit 4
// [basic.scope.scope]/4: an enumeration and a variable of its name do not correspond, so the enum-specifier
// after `int E` declares the enumeration (before S31: "redeclaration of 'E'"); [basic.lookup.general]/4:
// the variable hides it, and `enum E` finds it ([basic.lookup.elab]/1), in a declaration, a parameter, a
// cast and sizeof
int E = 3;
enum E { a, b };
int f(enum E e) { return e; }
int main() { enum E e = b; return E + f(e) + (int)sizeof(enum E) - (int)sizeof(int) + (int)(enum E)0; }
