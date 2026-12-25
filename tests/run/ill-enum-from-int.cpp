// expect: ill-formed
// [conv.integral]: an integer does not convert to an enumeration
enum E { a }; int main() { E e = 0; return e; }
