// expect: undefined
// [dcl.type.cv]/4: a modification of a const object by its trivial copy assignment operator, which copies its cells (catalogue const-object-trivial-assignment-constant: GCC's constant evaluator accepts this)
struct S { int a; };
int main() { const S s{1}; S t{2}; const_cast<S&>(s) = t; return 0; }
