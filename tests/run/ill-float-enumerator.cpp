// expect: ill-formed
// [dcl.enum]/5: an integral constant expression
enum E { A = 1.5 };
int main() { return A; }
