// expect: ill-formed
// [dcl.enum]/5: the next value is not representable
enum E : unsigned char { a = 255, b }; int main() { return 0; }
