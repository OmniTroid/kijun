// expect: undefined
// [dcl.type.cv]/4: a modification of a const union, by an assignment that would make another member active
union U { int a; long b; };
int main() { const U u{1}; const_cast<U&>(u).b = 3; return 0; }
