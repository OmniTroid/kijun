// expect: unspecified: a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12
// [expr.static.cast]/12: an address not aligned for int gives an unspecified pointer value
struct S { char c[8]; int i; }; int main() { S s{}; int* p = static_cast<int*>(static_cast<void*>(&s.c[1])); return 0; }
