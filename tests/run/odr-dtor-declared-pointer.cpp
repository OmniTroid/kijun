// expect: exit 0
// [basic.def.odr]/9, /12: a pointer to a class with a destructor declared and never defined invokes no destructor (S89)
struct S { ~S(); };
int main() { S* p = nullptr; return p ? 1 : 0; }
