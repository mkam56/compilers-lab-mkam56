/* core.o reads system_mode as a 32-bit signed integer (%d). */
extern int system_mode;

void apply_hotfix(void) {
    system_mode = 42;
}
