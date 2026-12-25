// expect: ill-formed
// [dcl.init.list]/3: narrowing
enum E : unsigned char { a }; int main() { E e{300}; return 0; }
