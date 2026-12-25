// expect: undefined: access to a member of a union that has no active member [basic.life]/8
// [class.base.init]/9: no initialization is performed for an anonymous union member none of whose
// members is designated or has a default member initializer, so no member is active; reading one
// accesses an object outside its lifetime ([basic.life]/8)
struct S { union { int a; char b; }; int x; S() : x(1) {} };
int main() { S s; return s.a; }
