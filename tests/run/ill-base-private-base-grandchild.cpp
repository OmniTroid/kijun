// expect: ill-formed
// [class.access.base]/1, /5: a public member of a private base is inaccessible in a class derived from the derived class
struct B { int mi = 1; }; struct D : private B { }; struct DD : D { int f() { return mi; } }; int main() { DD d; return d.f(); }
