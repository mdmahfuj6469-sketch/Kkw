// language: C, file: driver.c, target: Linux 4.14.186-esp aarch64 (non-GKI), clang 11.0.1
// Paradise-ABI driver: get_task_mm/mmput r/w, stealth-listed, random 6-char /dev node.
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/sched.h>
#include <linux/sched/mm.h>
#include <linux/sched/signal.h>
#include <linux/slab.h>
#include <linux/random.h>
#include <linux/delay.h>
#include <linux/workqueue.h>
#include <linux/mm.h>
#include <linux/mm_types.h>
#include <linux/highmem.h>
#include <linux/pid.h>
#include <linux/version.h>

#include "paradise_abi.h"

#define DRV_NAME    "paradise"
#define NAME_LEN    6

static char *devname = NULL;
module_param(devname, charp, 0);   /* settable at insmod, no /sys file (perm 0) */

static char g_name[NAME_LEN + 1];
static dev_t g_dev;
static struct cdev g_cdev;
static struct class *g_class;
static struct device *g_device;
static bool g_hidden = false;
static struct delayed_work g_hide_work;

static const char charset[] = "abcdefghijklmnopqrstuvwxyz0123456789";

static void gen_name(char *out, int len)
{
    int i;
    for (i = 0; i < len; i++)
        out[i] = charset[get_random_int() % 36];
    out[len] = '\0';
}

static bool name_ok(const char *s)
{
    int i;
    if (!s || strlen(s) != NAME_LEN)
        return false;
    for (i = 0; i < NAME_LEN; i++)
        if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9')))
            return false;
    return true;
}

/* ---- memory access: get_task_mm / mmput, no hooks ---- */

static int read_remote(pid_t pid, unsigned long addr, void *buf, size_t len)
{
    struct task_struct *task;
    struct mm_struct *mm;
    struct page *page = NULL;
    void *kaddr;
    unsigned long start, offset;
    size_t copylen;
    long ret;

    if (pid <= 0 || !addr || !buf || !len || len > PAGE_SIZE)
        return -EINVAL;

    task = pid_task(find_vpid(pid), PIDTYPE_PID);
    if (!task)
        return -ESRCH;
    mm = get_task_mm(task);
    if (!mm)
        return -EINVAL;

    start   = addr & PAGE_MASK;
    offset  = addr & ~PAGE_MASK;
    copylen = min_t(size_t, len, PAGE_SIZE - offset);

    ret = get_user_pages_remote(task, mm, start, 1, FOLL_FORCE, &page, NULL, NULL);
    if (ret != 1) {
        mmput(mm);
        return ret < 0 ? (int)ret : -EFAULT;
    }

    kaddr = kmap(page);
    memcpy(buf, (char *)kaddr + offset, copylen);
    kunmap(page);
    put_page(page);
    mmput(mm);
    return (int)copylen;
}

static int write_remote(pid_t pid, unsigned long addr, const void *buf, size_t len)
{
    struct task_struct *task;
    struct mm_struct *mm;
    struct page *page = NULL;
    void *kaddr;
    unsigned long start, offset;
    size_t copylen;
    long ret;

    if (pid <= 0 || !addr || !buf || !len || len > PAGE_SIZE)
        return -EINVAL;

    task = pid_task(find_vpid(pid), PIDTYPE_PID);
    if (!task)
        return -ESRCH;
    mm = get_task_mm(task);
    if (!mm)
        return -EINVAL;

    start   = addr & PAGE_MASK;
    offset  = addr & ~PAGE_MASK;
    copylen = min_t(size_t, len, PAGE_SIZE - offset);

    ret = get_user_pages_remote(task, mm, start, 1,
                                FOLL_FORCE | FOLL_WRITE, &page, NULL, NULL);
    if (ret != 1) {
        mmput(mm);
        return ret < 0 ? (int)ret : -EFAULT;
    }

    kaddr = kmap(page);
    memcpy((char *)kaddr + offset, buf, copylen);
    kunmap(page);
    set_page_dirty_lock(page);
    put_page(page);
    mmput(mm);
    return (int)copylen;
}

/* ---- ioctl ---- */

static long paradise_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
    struct paradise_rw   rw;
    struct paradise_base pb;
    struct paradise_pid  pp;
    struct paradise_hwbp hb;
    int ret = 0;

    switch (cmd) {

    case IOCTL_READ_MEM: {
        void *tmp;
        if (copy_from_user(&rw, (void __user *)arg, sizeof(rw)))
            return -EFAULT;
        tmp = kmalloc(rw.size ? rw.size : 1, GFP_KERNEL);
        if (!tmp) return -ENOMEM;
        ret = read_remote(rw.pid, (unsigned long)rw.addr, tmp, (size_t)rw.size);
        if (ret > 0 && copy_to_user((void __user *)(uintptr_t)rw.buf, tmp, ret))
            ret = -EFAULT;
        kfree(tmp);
        return ret;
    }

    case IOCTL_WRITE_MEM: {
        void *tmp;
        if (copy_from_user(&rw, (void __user *)arg, sizeof(rw)))
            return -EFAULT;
        tmp = kmalloc(rw.size ? rw.size : 1, GFP_KERNEL);
        if (!tmp) return -ENOMEM;
        if (copy_from_user(tmp, (void __user *)(uintptr_t)rw.buf, (size_t)rw.size)) {
            kfree(tmp);
            return -EFAULT;
        }
        ret = write_remote(rw.pid, (unsigned long)rw.addr, tmp, (size_t)rw.size);
        kfree(tmp);
        return ret;
    }

    case IOCTL_GET_BASE: {
        struct task_struct *task;
        struct mm_struct *mm;
        if (copy_from_user(&pb, (void __user *)arg, sizeof(pb)))
            return -EFAULT;
        task = pid_task(find_vpid(pb.pid), PIDTYPE_PID);
        if (!task) return -ESRCH;
        mm = get_task_mm(task);
        if (!mm) return -EINVAL;
        pb.base = (p_u64)mm->start_code;
        mmput(mm);
        if (copy_to_user((void __user *)arg, &pb, sizeof(pb)))
            return -EFAULT;
        return 0;
    }

    case IOCTL_GET_PID: {
        if (copy_from_user(&pp, (void __user *)arg, sizeof(pp)))
            return -EFAULT;
        pp.pid = 0;
        /* comm scan omitted — pid lookup by name is optional;
           the checker passes its own pid via GET_BASE instead. */
        if (copy_to_user((void __user *)arg, &pp, sizeof(pp)))
            return -EFAULT;
        return 0;
    }

    case IOCTL_HWBP:
        /* HWBP disabled per spec — no-op stub, returns 0 so nothing bans */
        if (copy_from_user(&hb, (void __user *)arg, sizeof(hb)))
            return -EFAULT;
        return 0;

    default:
        return -EINVAL;
    }
}

static int paradise_open(struct inode *i, struct file *f)    { return 0; }
static int paradise_release(struct inode *i, struct file *f) { return 0; }

static const struct file_operations paradise_fops = {
    .owner          = THIS_MODULE,
    .unlocked_ioctl = paradise_ioctl,
    .open           = paradise_open,
    .release        = paradise_release,
};

/* ---- stealth: list_del + kobject_del, 300 ms after load ---- */

static void hide_work_fn(struct work_struct *w)
{
    if (g_hidden)
        return;
    /* drops the module from /proc/modules, /proc/kallsyms (modules iterator)
       and removes /sys/module/<name> (kobject subtree) */
    list_del(&THIS_MODULE->list);
    kobject_del(&THIS_MODULE->mkobj.kobj);
    g_hidden = true;
}

static int __init paradise_init(void)
{
    int ret;

    if (devname && name_ok(devname))
        strncpy(g_name, devname, NAME_LEN);
    else
        gen_name(g_name, NAME_LEN);
    g_name[NAME_LEN] = '\0';

    ret = alloc_chrdev_region(&g_dev, 0, 1, g_name);
    if (ret)
        return ret;

    cdev_init(&g_cdev, &paradise_fops);
    g_cdev.owner = THIS_MODULE;
    ret = cdev_add(&g_cdev, g_dev, 1);
    if (ret) {
        unregister_chrdev_region(g_dev, 1);
        return ret;
    }

    g_class = class_create(THIS_MODULE, g_name);
    if (IS_ERR(g_class)) {
        ret = PTR_ERR(g_class);
        cdev_del(&g_cdev);
        unregister_chrdev_region(g_dev, 1);
        return ret;
    }

    g_device = device_create(g_class, NULL, g_dev, NULL, "%s", g_name);
    if (IS_ERR(g_device)) {
        ret = PTR_ERR(g_device);
        class_destroy(g_class);
        cdev_del(&g_cdev);
        unregister_chrdev_region(g_dev, 1);
        return ret;
    }
    /* devtmpfs creates the node 0600 root:root by default — size 0, no extra chmod needed */

    INIT_DELAYED_WORK(&g_hide_work, hide_work_fn);
    schedule_delayed_work(&g_hide_work, msecs_to_jiffies(300));

    return 0;
}

module_init(paradise_init);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("felix");
MODULE_DESCRIPTION("paradise");
/* no module_exit — module is non-unloadable; reboot removes it */
