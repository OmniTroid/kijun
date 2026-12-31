// expect: exit 7
// [dcl.init.general]/9 (S81): as repr-read-bit-field-signed.cpp, value-initialized and then assigned, with automatic storage duration
struct S { int a : 3; };
int main() { S s = S(); s.a = -1; return *static_cast<unsigned char*>(static_cast<void*>(&s)); }
