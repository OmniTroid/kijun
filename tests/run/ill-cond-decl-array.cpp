// expect: ill-formed
// [stmt.pre]/4: the declarator of a condition shall not specify an array
int main() { if (int a[2] = {1, 2}) return a[0]; return 0; }
