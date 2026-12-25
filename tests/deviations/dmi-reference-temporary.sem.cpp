// expect: ill-formed
// [class.base.init]/13: default-initialization uses a default member initializer that binds a reference member to a temporary
struct S { const int& r = 5; }; int main() { S s; return s.r; }
