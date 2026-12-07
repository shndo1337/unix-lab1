#include <linux/delay.h>
#include <linux/module.h>
#include <linux/random.h>
#include <linux/workqueue.h>

#define WORK_COUNT 5
#define MAX_ACTIVE 2

struct lab_work {
	struct work_struct work;
	unsigned int id, stages, delay_ms;
	bool cancel, done;
};

static struct workqueue_struct *wq;
static struct lab_work items[WORK_COUNT];

static void work_fn(struct work_struct *work)
{
	struct lab_work *w = container_of(work, struct lab_work, work);
	unsigned int s;

	for (s = 0; s < w->stages && !READ_ONCE(w->cancel); s++) {
		msleep(w->delay_ms);
		pr_info("tsulab: работа %u, этап %u/%u\n", w->id, s + 1, w->stages);
	}
	w->done = (s == w->stages);
}

static int __init tsulab_init(void)
{
	unsigned int i;

	wq = alloc_workqueue("tsulab_queue", WQ_UNBOUND, MAX_ACTIVE);
	if (!wq)
		return -ENOMEM;

	for (i = 0; i < WORK_COUNT; i++) {
		items[i].id = i + 1;
		items[i].stages = 2 + get_random_u32() % 4;
		items[i].delay_ms = 1000 + (get_random_u32() % 3) * 500;
		INIT_WORK(&items[i].work, work_fn);
		queue_work(wq, &items[i].work);
	}
	return 0;
}

static void __exit tsulab_exit(void)
{
	unsigned int i, done = 0;

	for (i = 0; i < WORK_COUNT; i++)
		WRITE_ONCE(items[i].cancel, true);
	for (i = 0; i < WORK_COUNT; i++) {
		cancel_work_sync(&items[i].work);
		done += items[i].done;
		pr_info("tsulab: работа %u %s\n", items[i].id,
			items[i].done ? "завершена" : "отменена");
	}
	destroy_workqueue(wq);
	pr_info("tsulab: модуль выгружен (завершено=%u, отменено=%u)\n",
		done, WORK_COUNT - done);
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("tsulab");
