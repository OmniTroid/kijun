// expect: ill-formed
// [dcl.enum]/2: the same identifier twice
enum E { a, a }; int main() { return 0; }
