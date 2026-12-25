// expect: ill-formed
// [conv.ptr]/3: B is a virtual base class of X and a non-virtual base class of Z, two subobjects of AA
struct B { int x; };
struct X : virtual B { };
struct Z : B { };
struct AA : X, Z { };
int main() { AA aa; B* p = &aa; return 0; }
