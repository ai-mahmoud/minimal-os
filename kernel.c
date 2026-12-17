// MiniOS kernel
// the bootloader jumps to entry.asm, which calls kernel_main() at the bottom of this file

#define WHITE 0x0F
#define GRAY 0x07
#define GREEN 0x0A
#define YELLOW 0x0E
#define RED 0x0C
#define CYAN 0x0B

// text mode screen memory. 80x25, every character is 2 bytes: the char and its color
volatile unsigned short *screen = (unsigned short *)0xB8000;

void put_char(int row, int col, char c, int color) {
    screen[row * 80 + col] = (color << 8) | c;
}

void print(int row, int col, const char *s, int color) {
    for (int i = 0; s[i] != 0; i++)
        put_char(row, col + i, s[i], color);
}

// prints n and returns how many digits it printed
int print_num(int row, int col, int n, int color) {
    char digits[10];
    int len = 0;
    do {
        digits[len] = '0' + n % 10;
        n = n / 10;
        len++;
    } while (n > 0);
    for (int i = 0; i < len; i++)
        put_char(row, col + i, digits[len - 1 - i], color);
    return len;
}

void print_hex(int row, int col, unsigned int n, int color) {
    char hex[] = "0123456789ABCDEF";
    print(row, col, "0x", color);
    for (int i = 0; i < 5; i++)
        put_char(row, col + 2 + i, hex[(n >> (16 - 4 * i)) & 0xF], color);
}

void clear_screen() {
    for (int i = 0; i < 80 * 25; i++)
        screen[i] = (GRAY << 8) | ' ';
}

// no timer, so we just waste time in a loop
void delay(int n) {
    for (volatile int i = 0; i < n * 10000000; i++) {
    }
}


// ===== memory manager =====
// 64 KB of memory starting at 0x20000, split into 64 blocks of 1 KB.
// owner[i] is the pid using block i, 0 if it's free. we use first fit.

#define MEM_START 0x20000
#define BLOCKS 64

int owner[BLOCKS];

int mem_alloc(int pid, int size) {
    int free_count = 0;
    for (int i = 0; i < BLOCKS; i++) {
        if (owner[i] == 0)
            free_count++;
        else
            free_count = 0;

        if (free_count == size) {
            int start = i - size + 1;
            for (int j = start; j <= i; j++)
                owner[j] = pid;
            return start;
        }
    }
    return -1; // no free space big enough
}

void mem_free(int pid) {
    for (int i = 0; i < BLOCKS; i++)
        if (owner[i] == pid)
            owner[i] = 0;
}

int mem_used() {
    int used = 0;
    for (int i = 0; i < BLOCKS; i++)
        if (owner[i] != 0)
            used++;
    return used;
}

int biggest_hole() {
    int best = 0, count = 0;
    for (int i = 0; i < BLOCKS; i++) {
        if (owner[i] == 0)
            count++;
        else
            count = 0;
        if (count > best)
            best = count;
    }
    return best;
}


// ===== processes =====

#define NEW 0
#define READY 1
#define RUNNING 2
#define WAITING 3
#define DONE 4

const char *state_names[] = {"NEW", "READY", "RUNNING", "WAITING", "DONE"};
int state_colors[] = {GRAY, YELLOW, GREEN, CYAN, GRAY};

struct process {
    int pid;
    char *name;
    int arrival;  // tick when it's created
    int work;     // how many ticks of cpu it still needs
    int size;     // memory it needs in KB
    int io_every; // goes to WAITING after this many ticks of running (0 = never)
    int state;
    int mem;      // first memory block it got, -1 = none
    int ran;      // ticks it has run
    int io_left;  // ticks left in WAITING
};

#define NPROC 6
struct process procs[NPROC] = {
    {1, "shell",    0, 6,  8,  3},
    {2, "editor",   1, 8,  16, 0},
    {3, "compiler", 2, 10, 24, 4},
    {4, "music",    4, 5,  12, 2},
    {5, "backup",   5, 7,  20, 0},
    {6, "game",     7, 6,  6,  0},
};

// ready queue (circular array)
int queue[16];
int head = 0, tail = 0, count = 0;

void enqueue(int i) {
    queue[tail] = i;
    tail = (tail + 1) % 16;
    count++;
}

int dequeue() {
    int i = queue[head];
    head = (head + 1) % 16;
    count--;
    return i;
}

#define QUANTUM 2
#define IO_TIME 2

int tick = 0;
int current = -1; // index of the running process, -1 if none
int slice = 0;    // how long the current one has been running
int switches = 0;


// ===== event log (last 9 events) =====

struct event {
    int tick;
    char *name;
    char *text;
    int color;
};

struct event events[9];
int num_events = 0;

void log_event(char *name, char *text, int color) {
    if (num_events == 9) {
        for (int i = 0; i < 8; i++)
            events[i] = events[i + 1];
        num_events = 8;
    }
    events[num_events].tick = tick;
    events[num_events].name = name;
    events[num_events].text = text;
    events[num_events].color = color;
    num_events++;
}


// ===== dashboard =====

void draw_dashboard() {
    clear_screen();
    print(0, 0, " MiniOS dashboard ", 0x1F);
    print(0, 20, "tick:", WHITE);
    print_num(0, 26, tick, WHITE);
    print(0, 32, "context switches:", WHITE);
    print_num(0, 50, switches, WHITE);
    print(0, 55, "ready queue:", WHITE);
    print_num(0, 68, count, WHITE);

    print(2, 0, "PID  NAME       STATE     MEM     ADDRESS   CPU LEFT", WHITE);
    for (int i = 0; i < NPROC; i++) {
        struct process *p = &procs[i];
        int row = 3 + i;
        if (tick < p->arrival) {
            print_num(row, 0, p->pid, GRAY);
            print(row, 5, p->name, GRAY);
            print(row, 16, "(not created yet)", GRAY);
            continue;
        }
        int c = state_colors[p->state];
        print_num(row, 0, p->pid, c);
        print(row, 5, p->name, c);
        print(row, 16, state_names[p->state], c);
        int len = print_num(row, 26, p->size, c);
        print(row, 26 + len, " KB", c);
        if (p->mem >= 0)
            print_hex(row, 34, MEM_START + p->mem * 1024, c);
        else
            print(row, 34, "-", c);
        print_num(row, 44, p->work, c);
    }

    print(10, 0, "Memory map (1 char = 1 KB, number = owner pid, . = free):", WHITE);
    for (int i = 0; i < BLOCKS; i++) {
        if (owner[i] == 0)
            put_char(11, i, '.', GRAY);
        else
            put_char(11, i, '0' + owner[i], owner[i] * 16 + WHITE); // background color = pid
    }
    print(12, 0, "used:", WHITE);
    int len = print_num(12, 6, mem_used(), GREEN);
    print(12, 6 + len, " / 64 KB", WHITE);
    print(12, 20, "free:", WHITE);
    print_num(12, 26, BLOCKS - mem_used(), GREEN);
    print(12, 32, "biggest free hole:", WHITE);
    print_num(12, 51, biggest_hole(), GREEN);

    print(14, 0, "Events:", WHITE);
    for (int i = 0; i < num_events; i++) {
        int row = 15 + i;
        print(row, 2, "t=", events[i].color);
        int n = print_num(row, 4, events[i].tick, events[i].color);
        print(row, 5 + n, events[i].name, events[i].color);
        int name_len = 0;
        while (events[i].name[name_len] != 0)
            name_len++;
        print(row, 6 + n + name_len, events[i].text, events[i].color);
    }
}


// ===== scheduler =====

int all_done() {
    for (int i = 0; i < NPROC; i++)
        if (procs[i].state != DONE)
            return 0;
    return 1;
}

void scheduler_tick() {
    // new processes try to get memory
    for (int i = 0; i < NPROC; i++) {
        struct process *p = &procs[i];
        if (p->state != NEW || tick < p->arrival)
            continue;
        if (tick == p->arrival)
            log_event(p->name, "created (NEW)", WHITE);

        p->mem = mem_alloc(p->pid, p->size);
        if (p->mem >= 0) {
            p->state = READY;
            enqueue(i);
            log_event(p->name, "got memory -> READY", YELLOW);
        } else if (tick == p->arrival) {
            log_event(p->name, "not enough memory, waits", RED);
        }
    }

    // waiting processes finish their I/O
    for (int i = 0; i < NPROC; i++) {
        struct process *p = &procs[i];
        if (p->state == WAITING) {
            p->io_left--;
            if (p->io_left == 0) {
                p->state = READY;
                enqueue(i);
                log_event(p->name, "I/O done -> READY", YELLOW);
            }
        }
    }

    // run the current process for one tick
    if (current != -1) {
        struct process *p = &procs[current];
        p->work--;
        p->ran++;
        slice++;

        // write something into its memory so it actually uses it
        char *mem = (char *)(MEM_START + p->mem * 1024);
        mem[p->ran] = p->pid;

        if (p->work == 0) {
            p->state = DONE;
            mem_free(p->pid);
            log_event(p->name, "finished, memory freed", GREEN);
            current = -1;
        } else if (p->io_every != 0 && p->ran % p->io_every == 0) {
            p->state = WAITING;
            p->io_left = IO_TIME;
            log_event(p->name, "waits for I/O", CYAN);
            current = -1;
        } else if (slice >= QUANTUM && count > 0) {
            // used its time slice and someone else is waiting
            p->state = READY;
            enqueue(current);
            current = -1;
        }
    }

    // cpu is free: take the next one from the ready queue (it runs next tick)
    if (current == -1 && count > 0) {
        current = dequeue();
        procs[current].state = RUNNING;
        slice = 0;
        switches++;
    }
}


// ===== start =====

int row;

void init_message(char *text) {
    print(row, 0, "[INIT] ", GREEN);
    print(row, 7, text, WHITE);
    row++;
    delay(5);
}

void kernel_main() {
    // the BIOS saves the cursor row at address 0x451, so we print under the boot messages
    row = *(unsigned char *)0x451 + 1;

    init_message("Kernel started in 32-bit protected mode");

    for (int i = 0; i < BLOCKS; i++)
        owner[i] = 0;
    init_message("Memory manager ready: 64 KB at 0x20000, 64 blocks of 1 KB");

    for (int i = 0; i < NPROC; i++) {
        procs[i].state = NEW;
        procs[i].mem = -1;
        procs[i].ran = 0;
    }
    init_message("Process table ready: 6 processes");
    init_message("Scheduler: round robin, time slice = 2 ticks");
    init_message("Starting dashboard...");
    delay(10);

    while (!all_done()) {
        scheduler_tick();
        draw_dashboard();
        delay(10);
        tick++;
    }
    tick--;
    draw_dashboard();
    print(24, 0, "All processes finished. System halted.", GREEN);
}
