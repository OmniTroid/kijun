// expect: exit 1
// [basic.lookup.argdep]/3: a fundamental type has no associated entities, and an enumeration of the
// global namespace associates only the global namespace: only ordinary lookup's ::f
namespace N { int f(int) { return 2; } }
int f(int) { return 1; }
int main() { return f(3); }
