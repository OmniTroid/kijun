// expect: ill-formed: line 3: 'main' is defined as deleted ([basic.start.main]/3)
// [basic.start.main]/3: a program that defines main as deleted is ill-formed (S86)
int main() = delete;
