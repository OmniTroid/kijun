// expect: undefined: unsequenced modification and access of an object [intro.execution]/10
int main() { int i = 0; return (i = 1) + i; }
