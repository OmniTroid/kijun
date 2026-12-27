// expect: ill-formed
// [basic.type.qualifier]/3: `const` applied to an array type through a typedef-name attaches to its elements
// (its example's `const CA arr2`), so they cannot be assigned; was accepted before S39
typedef char CA[5];
const CA arr2 = { 0 };
int main() { arr2[0] = 1; return 0; }
