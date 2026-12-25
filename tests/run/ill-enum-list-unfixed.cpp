// expect: ill-formed
// [dcl.init.list]/3: only with a fixed underlying type
enum E { a }; int main() { E e{0}; return e; }
