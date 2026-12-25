// expect: ill-formed
// [dcl.enum]/5: a converted constant expression of the underlying type
enum E : unsigned char { a = 256 }; int main() { return 0; }
