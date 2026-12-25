// expect: ill-formed
// [class.dtor]/14: main cannot name the private destructor its variable invokes.
class X { ~X() {} };
int main() { X x; return 0; }
