/* Peanut-GB only needs abort() */
#define abort() __builtin_trap()
