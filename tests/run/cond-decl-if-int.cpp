// expect: exit 3
// [stmt.pre]/5, /6: a condition that declares a variable, the decision variable contextually converted to bool (S79; before,
// a stop)
int main() { if (int x = 3) return x; return 0; }
