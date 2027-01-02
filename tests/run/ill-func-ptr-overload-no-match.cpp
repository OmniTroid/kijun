// expect: ill-formed: line 5: no function of the overload set 'f' has the function type of the target type void(*)(int)
// [over.over]/2, /5 (S92): no function of the overload set has the target's function type
int f(int) { return 0; }
int f(long) { return 1; }
int main() { void (*p)(int) = f; return 0; }
