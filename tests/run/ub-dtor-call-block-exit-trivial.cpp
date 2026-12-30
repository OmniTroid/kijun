// expect: undefined: an object whose lifetime an explicit destructor call ended is destroyed again, its trivial destructor invoked (MODEL.md 9.1 [I]) [class.dtor]/18
// [class.dtor]/14, /18 (S61; MODEL.md 9.1 [I], docs/UNCLEAR.md): the same for a class with a trivial destructor, which the block's
// exit invokes for an object whose lifetime has ended
struct S { int v; };
int main() { { S s{1}; s.~S(); } return 0; }
