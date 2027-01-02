// expect: ill-formed
// [dcl.init.ref]/5.4 (S90): an rvalue reference to non-const does not bind an xvalue of a const type
struct S { int v; }; int main() { S s{1}; S&& r = static_cast<const S&&>(s); return r.v; }
