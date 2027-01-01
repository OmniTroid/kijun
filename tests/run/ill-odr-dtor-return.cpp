// expect: ill-formed (no diagnostic required)
// [stmt.return]/3: a return statement potentially invokes the destructor of the result object, even where the copy is
// elided, in a function never called too ([basic.def.odr]/9, /12; S89)
struct S { ~S(); };
S f() { return S(); }
int main() { return 0; }
