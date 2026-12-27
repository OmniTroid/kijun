// expect: ill-formed
// [over.match.funcs.general]/5, [class.copy.assign]: no assignment operator of `S` takes a prvalue of type
// `const S` as its object; was accepted before S39
struct S { int a; };
int main() { S s{3}, t{4}; static_cast<const S>(s) = t; return s.a; }
