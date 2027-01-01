// Coroutines are recognized, but this version of the interpreter does not run them.
int next() {
    co_yield 1;
}
