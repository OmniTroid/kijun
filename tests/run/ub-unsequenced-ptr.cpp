// expect: undefined: unsequenced modification and access of an object [intro.execution]/10
int main() { int a[2]; a[0] = 0; a[1] = 0; int* p = a; return *p + (*p = 3); }
