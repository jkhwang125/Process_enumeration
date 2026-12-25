#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/sched/task.h>
#include <linux/pid.h>

#define IOCTL_GET_PROC_NAME _IOWR('p', 1, struct proc_query)

struct proc_query {
    pid_t pid;
    char comm[TASK_COMM_LEN];
};

static long procname_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    struct proc_query q;
    struct task_struct *task;

    if (cmd != IOCTL_GET_PROC_NAME)
        return -EINVAL;

    if (copy_from_user(&q, (void __user *)arg, sizeof(q)))
        return -EFAULT;

    rcu_read_lock();
    task = pid_task(find_vpid(q.pid), PIDTYPE_PID);
    if (!task) {
        rcu_read_unlock();
        return -ESRCH;
    }
    get_task_comm(q.comm, task);
    rcu_read_unlock();

    if (copy_to_user((void __user *)arg, &q, sizeof(q)))
        return -EFAULT;

    return 0;
}

static const struct file_operations procname_fops = {
    .owner = THIS_MODULE,
    .unlocked_ioctl = procname_ioctl,
};

static struct miscdevice procname_dev = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "procname",
    .fops = &procname_fops,
    .mode = 0666,
};

static int __init procname_init(void)
{
    return misc_register(&procname_dev);
}

static void __exit procname_exit(void)
{
    misc_deregister(&procname_dev);
}

module_init(procname_init);
module_exit(procname_exit);
MODULE_LICENSE("GPL");

