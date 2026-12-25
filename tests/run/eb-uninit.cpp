// expect: erroneous: read of an uninitialized object [basic.indet]/2
int main() { int x; return x; }
