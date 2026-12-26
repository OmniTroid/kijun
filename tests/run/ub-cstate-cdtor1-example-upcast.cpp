// expect: undefined: a base class of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, its first example: `pa = &bobj` converts a pointer to `bobj` to a pointer to its base
// class before its non-trivial constructor begins (functions declared before `bobj` and defined after it).
// Clang and GCC do not diagnose it at run time.
struct X { int i; };
struct Y : X { Y(); };                  // non-trivial
Y::Y() {}
struct A { int a; };
struct B : public A { int j; Y y; };    // non-trivial
A* getPA();
A* pa = getPA();                        // undefined behavior: upcast to a base class type
B bobj;
A* getPA() { return &bobj; }
int main() { return 0; }
