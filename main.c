/**
 * Small benchmark program to measure the cost of different IPC mechanisms
 *
 * By default some of these will only work on multicore machines because they
 * employ userspace spinlocks.
 *
 * Add -D SUPPORT_SINGLE_CORE in order to insert sched_yield(), which has a small
 * static cost on multicore machines, in order to provide a poor quality userspace
 * wait
 */

#define _GNU_SOURCE
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

// compare against appropriate __atomic gcc intrinsics
#define READ_ONCE(p) (*((volatile typeof(p) *)(&p)))
#define WRITE_ONCE(p, v) (*((volatile typeof(p) *)&p) = v)

struct thread_info {
	uint8_t *buf;
	struct timespec *times[2];
	void (*wait)(struct thread_info *);
	void (*signal)(struct thread_info *);
	const char *name;
	int data_pid;
	int type;
	uint8_t id;
	pthread_t tid;
	pthread_cond_t *cond;
	pthread_mutex_t *mutex;
	sem_t *in;
	sem_t *out;
	int fd;
};

#define DEFAULT_ITERATIONS 1000
#define DEFAULT_SIZE 4096
static uint64_t iterations = DEFAULT_ITERATIONS;
static uint64_t sz = DEFAULT_SIZE;

static int do_pinning = 0;
static int pin_second_id = 1;
static int use_single = 0;
static int set_sched_rr = 0;

#define NUM_ITEMS (sz / sizeof(uint8_t))

static char *folder = ".";

uint64_t get_ts(struct timespec *ts) {
	return ts->tv_sec * 1000000000 + ts->tv_nsec;
}

void dump_times(struct thread_info *info) {
	size_t count;
	char *fname;
	int res;

	res = asprintf(&fname, "%s/%s_%d-%d.txt", folder, info->name, info->data_pid, info->id);
	(void)res;

	FILE *fp = fopen(fname, "wb");
	if (!fp) {
		printf("Unable to open output file %s", fname);
		exit(1);
	}

	for (count = 0; count < iterations+1; ++count) {
		fprintf(fp, "%zu,", get_ts(&info->times[0][count]));
	}
	fprintf(fp, "\n");
	for (count = 0; count < iterations+1; ++count) {
		fprintf(fp, "%zu,", get_ts(&info->times[1][count]));
	}
	fprintf(fp, "\n");
	fclose(fp);
	free(fname);
}

void init_thread_info(struct thread_info *t, const char *name, uint8_t *buf,
	uint8_t id, int is_thread, int data_pid,
	void (*wait)(struct thread_info *),
	void (*signal)(struct thread_info *))
{
	memset(t, 0, sizeof(*t));

	t->name = name;
	t->buf = buf;
	t->id = id;
	t->wait = wait;
	t->signal = signal;
	t->data_pid = data_pid;

	// when we use sched_setaffinity we need to either adjust the
	// entire pid or just the current thread. Default 0 (from memset)
	// is just the current thread, used in most variants
	if (!is_thread)
		t->type = getpid();

	t->times[0] = calloc(iterations+1, sizeof(*t->times[0]));
	t->times[1] = calloc(iterations+1, sizeof(*t->times[1]));
	if (!t->times[0] || !t->times[1]) {
		printf("unable to allocate timing structures\n");
		exit(1);
	}
}

/**
 * The first entry in the buffer is always skipped because in the shm version
 * it is used for a shared spinlock
 */
void process_buffer(uint8_t *buf, uint8_t check, uint8_t new) {
	size_t i;

	for (i = 1; i < NUM_ITEMS; ++i) {
		if (buf[i] != check) {
			printf("buffer failure in position %zu\n", i);
			exit(1);
		}
		buf[i] = new;
	}
}

void sockpair_wait(struct thread_info *info) {
	uint32_t msg = 0;
	recv(info->fd, &msg, sizeof(msg), 0);
}

void sockpair_signal(struct thread_info *info) {
	uint32_t msg = 0;
	send(info->fd, &msg, sizeof(msg), 0);
}

void shm_wait(struct thread_info *info) {
	uint8_t *buf = info->buf;
	uint8_t check = info->id;

	while (READ_ONCE(buf[0]) != check)
		;
}

void shm_yield_wait(struct thread_info *info) {
	uint8_t *buf = info->buf;
	uint8_t check = info->id;

	while (READ_ONCE(buf[0]) != check) {
		sched_yield();
	}
}

void shm_signal(struct thread_info *info) {
	uint8_t *buf = info->buf;
	WRITE_ONCE(buf[0], 1-info->id);
}

void sema_wait(struct thread_info *info) {
	sem_wait(info->in);
}

void sema_signal(struct thread_info *info) {
	sem_post(info->out);
}

void condvar_wait(struct thread_info *info) {
	pthread_mutex_lock(info->mutex);
	while (READ_ONCE(info->buf[0]) != info->id) {
		pthread_cond_wait(info->cond, info->mutex);
	}
	pthread_mutex_unlock(info->mutex);
}

void condvar_signal(struct thread_info *info) {
	pthread_mutex_lock(info->mutex);
	WRITE_ONCE(info->buf[0], 1-info->id);
	pthread_cond_signal(info->cond);
	pthread_mutex_unlock(info->mutex);
}

/**
 * This assumes that the system has two cores 0 and 1 which are the appropriate
 * targets for cpu affinity. On an AMD system like a ryzen 5950x, the hyperthreaded
 * core is at +16, so cores 0 and 1 represent different physical cores. This may or
 * may not be true on Intel systems because I haven't looked. It also assumes that
 * the cgroup you configured has the physical cores 0 and 1, as well as the matching
 * SMT cores 16 and 17 in the group so that there is nothing else running on those
 * cores for the best case numbers
 */
void set_cpu_core(struct thread_info *info) {
	int id = info->id;
	int pid = info->type;
	cpu_set_t cpus;

	if (set_sched_rr) {
		struct sched_param sp;
		sp.sched_priority = 50;
		sched_setscheduler(pid, SCHED_RR, &sp);
	}

	if (do_pinning) {
		CPU_ZERO(&cpus);

		if (id == 1)
			id = pin_second_id;

		CPU_SET(id, &cpus);
		sched_setaffinity(pid, sizeof(cpu_set_t), &cpus);
	}
}

void process(struct thread_info *info) {
	struct timespec *signal = info->times[0];
	struct timespec *wake = info->times[1];
	size_t count = 0;

	set_cpu_core(info);

	while (count < iterations+1) {
		info->wait(info);
		clock_gettime(CLOCK_MONOTONIC, &wake[count]);
		process_buffer(info->buf, info->id, 1-info->id);
		clock_gettime(CLOCK_MONOTONIC, &signal[count]);
		info->signal(info);
		count += 1;
	}

	dump_times(info);
}

void run_shm_ipc_test(void) {
	pid_t pid, data_pid;
	void (*sel_wait)(struct thread_info *) = shm_wait;
	uint8_t id;
	size_t count;
	uint8_t *buf;
	struct thread_info me;

	buf = mmap(0, sz, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (!buf)
		perror("mmap failure");

	memset(buf, 0, sz*sizeof(*buf));
	if (use_single)
		sel_wait = shm_yield_wait;

	data_pid = getpid();
	pid = fork();
	if (0 == pid)
		id = 1;
	else
		id = 0;

	init_thread_info(&me, "ipc_shm", buf, id, 0, data_pid, sel_wait, shm_signal);
	process(&me);
	munmap(buf, sz);
}

void run_sockpair_ipc_test(void) {
	pid_t pid, data_pid;
	uint8_t *buf;
	int sv[2];
	uint8_t id;
	int fd;
	struct thread_info me;

	buf = mmap(0, sz, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (!buf)
		perror("mmap failure");

	if (socketpair(AF_UNIX, SOCK_DGRAM, 0, sv) < 0) {
		perror("failed to create socket pair");
		exit(1);
	}

	data_pid = getpid();
	pid = fork();
	if (0 == pid) {
		fd = sv[0];
		id = 1;
	}
	else {
		fd = sv[1];
		id = 0;
	}

	init_thread_info(&me, "ipc_sockpair", buf, id, 0, data_pid, sockpair_wait, sockpair_signal);

	me.fd = fd;

	if (0 == pid) {
		sockpair_signal(&me);
	}

	process(&me);
	close(fd);
}

void *pthread_wrapper(void *arg) {
	struct thread_info *info = arg;
	process(info);
	return NULL;
}

void pthread_run(struct thread_info *me, struct thread_info *you) {
	void *result;

	pthread_create(&me->tid, NULL, pthread_wrapper, me);
	pthread_create(&you->tid, NULL, pthread_wrapper, you);
	pthread_join(me->tid, &result);
	pthread_join(you->tid, &result);
}

void run_thread_shm_test(void) {
	uint8_t *buf = calloc(sz, sizeof(*buf));
	void (*sel_wait)(struct thread_info *) = shm_wait;
	struct thread_info me;
	struct thread_info you;

	if (!buf) {
		printf("buf allocation failure\n");
		exit(1);
	}

	if (use_single)
		sel_wait = shm_yield_wait;

	init_thread_info(&me, "thread_shm", buf, 0, 1, getpid(), sel_wait, shm_signal);
	init_thread_info(&you, "thread_shm", buf, 1, 1, getpid(), sel_wait, shm_signal);

	pthread_run(&me, &you);
}

void run_thread_sema_test(void) {
	uint8_t *buf = calloc(sz, sizeof(*buf));
	sem_t sem[2];
	struct thread_info me;
	struct thread_info you;

	if (!buf) {
		printf("buf allocation failure\n");
		exit(1);
	}

	sem_init(&sem[0], 0, 1);
	sem_init(&sem[1], 0, 0);

	init_thread_info(&me, "thread_sema", buf, 0, 1, getpid(), sema_wait, sema_signal);
	init_thread_info(&you, "thread_sema", buf, 1, 1, getpid(), sema_wait, sema_signal);

	me.in = &sem[0];
	me.out = &sem[1];
	you.in = &sem[1];
	you.out = &sem[0];

	pthread_run(&me, &you);
}

void run_thread_condvar_test(void) {
	uint8_t *buf = calloc(sz, sizeof(*buf));
	pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
	pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
	struct thread_info me;
	struct thread_info you;

	if (!buf) {
		printf("buf allocation failure\n");
		exit(1);
	}

	init_thread_info(&me, "thread_condvar", buf, 0, 1, getpid(), condvar_wait, condvar_signal);
	init_thread_info(&you, "thread_condvar", buf, 1, 1, getpid(), condvar_wait, condvar_signal);

	me.cond = &cond;
	me.mutex = &mutex;
	you.cond = &cond;
	you.mutex = &mutex;

	pthread_run(&me, &you);
}

void usage(void) {
	printf("\n");
	printf("  ./ipc-bench [opts]\n");
	printf("\n");
	printf(" -t                Run timer test instead\n");
	printf(" -s                Use single cpu model (only applies to spinlock in shared memory modes\n");
	printf(" -r                Use SCHED_RR instead of default\n");
	printf(" -c [cgroup]       Reassign process to the named cgroup before testing\n");
	printf(" -p [id]           Pin second thread/process to core [id]. The first will be\n");
	printf("                   pinned to core 0 if this and -c are present\n");
	printf(" -f [name]         Folder prefix for output, default .\n");
	printf(" -m [mode]         Run specific test mode, see below\n");
	printf(" -i [num]          Repeat the test for [num] iterations\n");
	printf(" -n [num]          Operate on [num] bytes in the buffer\n");
	printf("\n");
	printf("  Possible values for mode:\n");
	printf("    m - shared memory ipc test between two processes (atomic counter)\n");
	printf("    p - sockpair ipc test between two processes (send/recv)\n");
	printf("    t - shared memory test between two threads (atomic counter)\n");
	printf("    x - shared memory test between two threads (semaphore)\n");
	printf("    c - shared memory test between two threads (condvar+mutex)\n");
	printf("\n");
	exit(1);
}

void timer_test(void) {
	size_t count;
	struct timespec start;
	struct timespec stop;
	uint64_t total;

	clock_gettime(CLOCK_MONOTONIC, &start);
	for (count = 0; count < iterations; ++count) {
		clock_gettime(CLOCK_MONOTONIC, &stop);
	}

	total = get_ts(&stop) - get_ts(&start);
	printf("Ran for %zu iterations in %zu ns (%f per iteration)\n", iterations,
		total, ((double)total)/iterations);
}

int main(int argc, char **argv) {
	char *cgroup;
	int use_cgroup = 0;
	char mode = 'm';
	int opt;
	int do_timer = 0;

	while ((opt = getopt(argc, argv, "c:p:tf:m:i:n:hsr")) != -1) {
		switch (opt) {
		case 'c':
			use_cgroup = 1;
			cgroup = optarg;
			break;
		case 'p':
			do_pinning = 1;
			pin_second_id = atoi(optarg);
			printf("pinning to cores 0 and %d\n", pin_second_id);
			break;
		case 't':
			do_timer = 1;
			break;
		case 'f':
			folder = optarg;
			break;
		case 'm':
			mode = optarg[0];
			break;
		case 'i':
			iterations = strtoul(optarg, NULL, 0);
			printf("using %lu iterations\n", iterations);
			break;
		case 'n':
			sz = strtoul(optarg, NULL, 0);
			printf("using %lu alloc size\n", sz);
			break;
		case 's':
			use_single = 1;
			break;
		case 'r':
			set_sched_rr = 1;
			break;
		default:
			printf("invalid argument: %c\n", opt);
			/* fallthrough */
		case 'h':
			usage();
			break;
		}
	}

	if (do_timer) {
		timer_test();
		return 0;
	}

	if (use_cgroup) {
		char path[128];
		int process_id = getpid();
		FILE *cgroupfp;
		snprintf(path, sizeof(path), "/sys/fs/cgroup/%s/cgroup.procs", cgroup);
		cgroupfp = fopen(path, "wb");

		if (!cgroupfp) {
			printf("Unable to open cgroup for `%s`\n", path);
			exit(1);
		}

		printf("Restricting to cgroup %s\n", cgroup);
		fprintf(cgroupfp, "%d\n", process_id);
		fclose(cgroupfp);
	}

	printf("running...\n");

	switch (mode) {
	case 'm':
		run_shm_ipc_test();
		break;
	case 'p':
		run_sockpair_ipc_test();
		break;
	case 't':
		run_thread_shm_test();
		break;
	case 'x':
		run_thread_sema_test();
		break;
	case 'c':
		run_thread_condvar_test();
		break;
	default:
		printf("invalid mode selected please try again\n");
	}
}
