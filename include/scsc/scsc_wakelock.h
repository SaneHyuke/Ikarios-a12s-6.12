/****************************************************************************
 *
 * Copyright (c) 2014 - 2020 Samsung Electronics Co., Ltd. All rights reserved
 *
 ****************************************************************************/

#ifndef _SCSC_WAKELOCK_H
#define _SCSC_WAKELOCK_H

#include <linux/device.h>
#include <linux/pm_wakeup.h>

struct scsc_wake_lock {
	struct wakeup_source *ws;
};

static inline void scsc_wake_lock_init(struct scsc_wake_lock *lock, const char *name)
{
	lock->ws = wakeup_source_register(NULL, name);
}

static inline void scsc_wake_lock_destroy(struct scsc_wake_lock *lock)
{
	if (lock && lock->ws) {
		wakeup_source_unregister(lock->ws);
		lock->ws = NULL;
	}
}

static inline void scsc_wake_lock_acquire(struct scsc_wake_lock *lock)
{
	if (lock && lock->ws)
		__pm_stay_awake(lock->ws);
}

static inline void scsc_wake_lock_timeout_acquire(struct scsc_wake_lock *lock, long timeout)
{
	if (lock && lock->ws)
		__pm_wakeup_event(lock->ws, jiffies_to_msecs(timeout));
}

static inline void scsc_wake_unlock_release(struct scsc_wake_lock *lock)
{
	if (lock && lock->ws)
		__pm_relax(lock->ws);
}

static inline int scsc_wake_lock_active(struct scsc_wake_lock *lock)
{
	return (lock && lock->ws) ? lock->ws->active : 0;
}

/*
 * Compatibility with legacy SCSC/Android wakelock API used in the 5.10 driver.
 * Old: wake_lock_init(&lock, WAKE_LOCK_SUSPEND, "name")
 * Some SCSC code also uses: wake_lock_init(NULL, &lock.ws, "name")
 */
#define WAKE_LOCK_SUSPEND 0

#define wake_lock_init(lock, arg2, name) \
	do { \
		if ((lock) == NULL) { \
			/* legacy SCSC variant: wake_lock_init(NULL, &ws, name) */ \
			struct wakeup_source **_wsp = (struct wakeup_source **)(void *)&(arg2); \
			*_wsp = wakeup_source_register(NULL, (name)); \
		} else { \
			scsc_wake_lock_init((struct scsc_wake_lock *)(lock), (name)); \
		} \
	} while (0)

#define wake_lock_destroy(lock)          scsc_wake_lock_destroy((struct scsc_wake_lock *)(lock))
#define wake_lock(lock)                  scsc_wake_lock_acquire((struct scsc_wake_lock *)(lock))
#define wake_lock_timeout(lock, timeout) scsc_wake_lock_timeout_acquire((struct scsc_wake_lock *)(lock), (timeout))
#define wake_unlock(lock)                scsc_wake_unlock_release((struct scsc_wake_lock *)(lock))
#define wake_lock_active(lock)           scsc_wake_lock_active((struct scsc_wake_lock *)(lock))

#endif /* _SCSC_WAKELOCK_H */
