// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/mutex.h>
#include <linux/poll.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#define NAME "sbpipe"
#define NDEVS 2
#define ATOMIC_BYTES 64U

static unsigned int capacity = 4096;
module_param(capacity, uint, 0444);
MODULE_PARM_DESC(capacity, "Bytes per device (minimum 64)");

struct sb_device {
	struct cdev cdev;
	struct mutex lock;
	wait_queue_head_t readers, writers;
	unsigned char *data;
	size_t head, tail, used;
	unsigned int nwriters;
};

static struct sb_device devices[NDEVS];
static dev_t base;
static struct class *sb_class;

static int sb_open(struct inode *inode, struct file *file)
{
	struct sb_device *d = container_of(inode->i_cdev, struct sb_device, cdev);
	int ret = stream_open(inode, file);

	if (ret)
		return ret;
	file->private_data = d;
	if (file->f_mode & FMODE_WRITE) {
		mutex_lock(&d->lock);
		WRITE_ONCE(d->nwriters, d->nwriters + 1);
		mutex_unlock(&d->lock);
	}
	return 0;
}

static int sb_release(struct inode *inode, struct file *file)
{
	struct sb_device *d = file->private_data;

	if (file->f_mode & FMODE_WRITE) {
		mutex_lock(&d->lock);
		WRITE_ONCE(d->nwriters, d->nwriters - 1);
		mutex_unlock(&d->lock);
		wake_up_interruptible(&d->readers);
	}
	return 0;
}

/* Wait conditions are hints. Recheck under the mutex after every wakeup. */
static ssize_t sb_read(struct file *file, char __user *buf, size_t len,
		       loff_t *pos)
{
	struct sb_device *d = file->private_data;
	size_t n, first;
	int ret;

	if (!len)
		return 0;
	for (;;) {
		if (mutex_lock_interruptible(&d->lock))
			return -ERESTARTSYS;
		if (d->used)
			break;
		if (!d->nwriters) {
			mutex_unlock(&d->lock);
			return 0;
		}
		mutex_unlock(&d->lock);
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		ret = wait_event_interruptible(d->readers,
				READ_ONCE(d->used) || !READ_ONCE(d->nwriters));
		if (ret)
			return ret;
	}

	n = min(len, d->used);
	first = min(n, capacity - d->tail);
	if (copy_to_user(buf, d->data + d->tail, first) ||
	    (n > first && copy_to_user(buf + first, d->data, n - first))) {
		mutex_unlock(&d->lock);
		return -EFAULT;
	}
	d->tail = (d->tail + n) % capacity;
	WRITE_ONCE(d->used, d->used - n);
	mutex_unlock(&d->lock);
	wake_up_interruptible(&d->writers);
	return n;
}

static ssize_t sb_write(struct file *file, const char __user *buf, size_t len,
			loff_t *pos)
{
	struct sb_device *d = file->private_data;
	size_t need = len <= ATOMIC_BYTES ? len : 1;
	size_t n, first;
	int ret;

	if (!len)
		return 0;
	for (;;) {
		if (mutex_lock_interruptible(&d->lock))
			return -ERESTARTSYS;
		if (capacity - d->used >= need)
			break;
		mutex_unlock(&d->lock);
		if (file->f_flags & O_NONBLOCK)
			return -EAGAIN;
		ret = wait_event_interruptible(d->writers,
				capacity - READ_ONCE(d->used) >= need);
		if (ret)
			return ret;
	}

	/* Both spans are free. Publish no bytes until both copies succeed. */
	n = min(len, capacity - d->used);
	first = min(n, capacity - d->head);
	if (copy_from_user(d->data + d->head, buf, first) ||
	    (n > first && copy_from_user(d->data, buf + first, n - first))) {
		mutex_unlock(&d->lock);
		return -EFAULT;
	}
	d->head = (d->head + n) % capacity;
	WRITE_ONCE(d->used, d->used + n);
	mutex_unlock(&d->lock);
	wake_up_interruptible(&d->readers);
	return n;
}

static __poll_t sb_poll(struct file *file, poll_table *wait)
{
	struct sb_device *d = file->private_data;
	__poll_t mask = 0;

	poll_wait(file, &d->readers, wait);
	poll_wait(file, &d->writers, wait);
	mutex_lock(&d->lock);
	if (d->used)
		mask |= EPOLLIN | EPOLLRDNORM;
	if (d->used < capacity)
		mask |= EPOLLOUT | EPOLLWRNORM;
	if (!d->nwriters)
		mask |= EPOLLHUP;
	mutex_unlock(&d->lock);
	return mask;
}

static const struct file_operations sb_fops = {
	.owner = THIS_MODULE,
	.open = sb_open,
	.release = sb_release,
	.read = sb_read,
	.write = sb_write,
	.poll = sb_poll,
};

static void sb_remove(int count)
{
	while (count > 0) {
		struct sb_device *d = &devices[--count];

		device_destroy(sb_class, base + count);
		cdev_del(&d->cdev);
		kvfree(d->data);
	}
	class_destroy(sb_class);
	unregister_chrdev_region(base, NDEVS);
}

static int __init sb_init(void)
{
	int i, ret;

	if (capacity < ATOMIC_BYTES)
		return -EINVAL;
	ret = alloc_chrdev_region(&base, 0, NDEVS, NAME);
	if (ret)
		return ret;
	sb_class = class_create(NAME);
	if (IS_ERR(sb_class)) {
		unregister_chrdev_region(base, NDEVS);
		return PTR_ERR(sb_class);
	}
	for (i = 0; i < NDEVS; i++) {
		struct sb_device *d = &devices[i];
		struct device *node;

		d->data = kvmalloc(capacity, GFP_KERNEL);
		if (!d->data) {
			ret = -ENOMEM;
			goto fail;
		}
		mutex_init(&d->lock);
		init_waitqueue_head(&d->readers);
		init_waitqueue_head(&d->writers);
		cdev_init(&d->cdev, &sb_fops);
		d->cdev.owner = THIS_MODULE;
		ret = cdev_add(&d->cdev, base + i, 1);
		if (ret) {
			kvfree(d->data);
			goto fail;
		}
		node = device_create(sb_class, NULL, base + i, NULL, NAME "%d", i);
		if (IS_ERR(node)) {
			ret = PTR_ERR(node);
			cdev_del(&d->cdev);
			kvfree(d->data);
			goto fail;
		}
	}
	pr_info("sbpipe: major=%u devices=%d capacity=%u\n", MAJOR(base), NDEVS, capacity);
	return 0;
fail:
	sb_remove(i);
	return ret;
}

static void __exit sb_exit(void)
{
	sb_remove(NDEVS);
	pr_info("sbpipe: unloaded\n");
}

module_init(sb_init);
module_exit(sb_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Ngoc");
MODULE_DESCRIPTION("Two independent concurrent byte FIFOs");
MODULE_VERSION("0.1");
