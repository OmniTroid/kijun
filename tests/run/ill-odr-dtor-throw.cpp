// expect: ill-formed
// [except.throw]/5: a throw-expression potentially invokes the destructor of the exception object, in a function never
// called too ([basic.def.odr]/9, /12; S89)
struct S { ~S(); };
void g() { throw S(); }
int main() { return 0; }
