// expect: exit 0
// [class.base.init]/14 is about the definition of a non-delegating constructor: T() declared and never defined or used
// invokes no ~S (S89)
struct S { ~S(); };
struct T { S s; T(); };
int main() { return 0; }
