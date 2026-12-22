/*
 * ju_timer.c - java.util.Timer and TimerTask on the cooperative runtime: there is no timer thread, the tasks that are
 * due run on the game thread at every Thread.sleep / Thread.yield (rt_add_sleep_pump), in the order of their times, and
 * a MIDlet that used a Timer lives on after its threads end (midlet.c). A task that sleeps does not start other tasks.
 * schedule(task, delay, period) counts the period from the last run, scheduleAtFixedRate from the last planned time.
 * Source: CLDC 1.1 / MIDP 2.0 API (IllegalStateException for a task already scheduled or cancelled, or a cancelled
 * Timer; IllegalArgumentException for a negative delay or a period that is not positive). Reliability: certain.
 */
#include "jl.h"

#define TASK(o) ((struct java_util_TimerTask *)(o))
#define TIMER(o) ((struct java_util_Timer *)(o))
#define M(n, d, f) {n, d, (RtFn)f}

enum { TASK_NEW, TASK_SCHEDULED, TASK_DONE, TASK_CANCELLED };

static jref tasks; /* the scheduled tasks, by time: a list through next_task */
static int inited, running;

static void unlink_task(jref task)
{
	jref *at = &tasks;
	while (*at && *at != task)
		at = &TASK(*at)->next_task;
	if (*at)
		*at = TASK(task)->next_task;
	TASK(task)->next_task = NULL;
}

static void link_task(jref task)
{
	jref *at = &tasks;
	while (*at && TASK(*at)->time <= TASK(task)->time)
		at = &TASK(*at)->next_task;
	TASK(task)->next_task = *at;
	*at = task;
}

static void run_task(jref task, jlong now)
{
	RT_NATIVE_FRAME(F, r, 1, "TimerTask.run()V");
	r[0] = task;
	unlink_task(task);
	TASK(task)->last = TASK(task)->time;
	if (TASK(task)->period > 0) {
		TASK(task)->time = (TASK(task)->fixed_rate ? TASK(task)->time : now) + TASK(task)->period;
		link_task(task);
	} else {
		TASK(task)->state = TASK_DONE;
	}
	((void (*)(jref))rt_find_method(task->cls, "run", "()V"))(task);
	if (rt_exc)
		rt_report_uncaught("TimerTask");
	rt_leave(&F);
}

/* Game thread, every sleep: each task that is due now runs once. */
static void timer_pump(void)
{
	jlong now = rt_time_millis();
	if (running)
		return;
	running = 1;
	while (tasks && TASK(tasks)->time <= now)
		run_task(tasks, now);
	running = 0;
}

int jl_timer_used(void) { return inited; }

static void schedule(jref self, jref task, jlong delay, jlong period, jint fixed_rate)
{
	if (rt_nchk(task))
		return;
	if (delay < 0 || period < 0) {
		rt_throw_new(&java_lang_IllegalArgumentException__class, "timer delay or period");
		return;
	}
	if (TIMER(self)->cancelled || TASK(task)->state != TASK_NEW) {
		rt_throw_new(&java_lang_IllegalStateException__class, "timer cancelled, or task already scheduled or cancelled");
		return;
	}
	if (!inited) {
		inited = 1;
		rt_root_add(&tasks);
		rt_add_sleep_pump(timer_pump);
	}
	TASK(task)->timer = self;
	TASK(task)->state = TASK_SCHEDULED;
	TASK(task)->time = rt_time_millis() + delay;
	TASK(task)->period = period;
	TASK(task)->fixed_rate = fixed_rate;
	link_task(task);
}

static void schedule_repeated(jref self, jref task, jlong delay, jlong period, jint fixed_rate)
{
	schedule(self, task, delay, period > 0 ? period : -1, fixed_rate);
}

void java_util_Timer__init__(jref self) { (void)self; }
void java_util_Timer_schedule__Ljava_util_TimerTask_2J(jref self, jref t, jlong delay) { schedule(self, t, delay, 0, 0); }

void java_util_Timer_schedule__Ljava_util_TimerTask_2JJ(jref self, jref t, jlong delay, jlong period)
{
	schedule_repeated(self, t, delay, period, 0);
}

void java_util_Timer_scheduleAtFixedRate__Ljava_util_TimerTask_2JJ(jref self, jref t, jlong delay, jlong period)
{
	schedule_repeated(self, t, delay, period, 1);
}

void java_util_Timer_cancel__(jref self)
{
	TIMER(self)->cancelled = 1;
	for (jref t = tasks, next; t; t = next) {
		next = TASK(t)->next_task;
		if (TASK(t)->timer == self) {
			unlink_task(t);
			TASK(t)->state = TASK_CANCELLED;
		}
	}
}

void java_util_TimerTask__init__(jref self) { (void)self; }

/* True when the call prevents at least one run. */
jint java_util_TimerTask_cancel__(jref self)
{
	jint was = TASK(self)->state == TASK_SCHEDULED;
	unlink_task(self);
	TASK(self)->state = TASK_CANCELLED;
	return was;
}

jlong java_util_TimerTask_scheduledExecutionTime__(jref self) { return TASK(self)->last; }

static const RtMethod timer_methods[] = {
	M("schedule", "(Ljava/util/TimerTask;J)V", java_util_Timer_schedule__Ljava_util_TimerTask_2J),
	M("schedule", "(Ljava/util/TimerTask;JJ)V", java_util_Timer_schedule__Ljava_util_TimerTask_2JJ),
	M("scheduleAtFixedRate", "(Ljava/util/TimerTask;JJ)V", java_util_Timer_scheduleAtFixedRate__Ljava_util_TimerTask_2JJ),
	M("cancel", "()V", java_util_Timer_cancel__),
};

RtClass java_util_Timer__class = {
	.name = "java/util/Timer", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC, .size = sizeof(struct java_util_Timer),
	.methods = timer_methods, .nmethods = sizeof(timer_methods) / sizeof(timer_methods[0]), .init_state = RT_INIT_DONE,
};

static const RtMethod task_methods[] = {
	M("cancel", "()Z", java_util_TimerTask_cancel__),
	M("scheduledExecutionTime", "()J", java_util_TimerTask_scheduledExecutionTime__),
};
static const uint16_t task_refs[] = {offsetof(struct java_util_TimerTask, timer), offsetof(struct java_util_TimerTask, next_task)};
static RtClass *const task_ifaces[] = {&java_lang_Runnable__class};

RtClass java_util_TimerTask__class = {
	.name = "java/util/TimerTask", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC | RT_ACC_ABSTRACT,
	.interfaces = task_ifaces, .ninterfaces = 1, .size = sizeof(struct java_util_TimerTask), .refs = task_refs, .nrefs = 2,
	.methods = task_methods, .nmethods = sizeof(task_methods) / sizeof(task_methods[0]), .init_state = RT_INIT_DONE,
};
