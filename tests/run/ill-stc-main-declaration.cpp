// expect: ill-formed
// [basic.start.main]/3: a declaration of main with static
static int main();
int main() { return 0; }
