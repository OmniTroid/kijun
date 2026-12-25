// expect: erroneous: read of an uninitialized object [basic.indet]/2
// a jump past a declaration without an initializer is allowed; the object has no value
int main() { switch (1) { int x; case 1: return x; } return 0; }
