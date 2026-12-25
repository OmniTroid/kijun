// expect: ill-formed
// [dcl.enum]/5: no integral type can hold the incremented value
enum E { c = 18446744073709551615u, d };
int main() { return d == 0; }
