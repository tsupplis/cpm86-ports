#ifndef CONFIG_H
#define CONFIG_H

/* One zero-initialized snapshot per invocation. Empty strings mean that
 * the platform cannot supply the field. Only a confirmed absence is None. */
typedef struct {
    char system[32], bdos[8], shell[9], mode[16];
    char vendor[24], date[9], processor[32], math[12];
    char base[12], free_ram[12], extended[12];
    char limit[12], usable[12], largest_now[12];
    char adapter[20], switches[5], video_ram[12], video_address[8];
    char current[4], user[4], logged[50];
    char floppy[12], hard[12], clock[16], game[12];
    int floppy_count;
    char floppy_type[4][16];
    unsigned hard_mb[128];
    char serial[52], parallel[40];
} system_config_t;

void read_identity(system_config_t *info, int type, int version, int nec);
void read_memory(system_config_t *info, int type, int version);
void read_system(system_config_t *info, int nec);
int read_machine(system_config_t *info);
void read_bios(system_config_t *info);

#endif
