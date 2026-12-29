// expect: exit 1
// [basic.start.static]/2: a namespace-scope pointer initialized by a call of a constexpr function whose result points to
// an object with static storage duration is constant-initialized (the constant mode's value written as the address), so
// an earlier dynamic initialization reads it (S53; before, dynamic initialization, and `y` read the null pointer value)
int f();
int y = f();
int g = 3;
constexpr int* id(int* p) { return p; }
int* q = id(&g);
int f() { return q == &g; }
int main() { return y; }
