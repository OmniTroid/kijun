// expect: ill-formed
// [class.access.base]/3 (example): a static member of a private base named in a class derived from the derived class
struct B { static int si; }; int B::si = 3; struct D : private B { }; struct DD : D { int f() { return si; } }; int main() { DD d; return d.f(); }
