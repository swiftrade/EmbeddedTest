#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/timer.h>
#include <linux/jiffies.h>

#define DEVICE_NAME   "sensor"
#define CLASS_NAME    "sensor_class"
#define NUM_SENSORS   4

/* Sensor types */
#define SENSOR_TEMP     0
#define SENSOR_HUMID    1
#define SENSOR_LIGHT    2
#define SENSOR_ACCEL    3

/* ioctl commands */
#define SENSOR_MAGIC        'S'
#define SENSOR_SET_TYPE     _IOW(SENSOR_MAGIC, 1, int)
#define SENSOR_GET_TYPE     _IOR(SENSOR_MAGIC, 2, int)
#define SENSOR_SET_RATE     _IOW(SENSOR_MAGIC, 3, int)
#define SENSOR_GET_RATE     _IOR(SENSOR_MAGIC, 4, int)
#define SENSOR_RESET        _IO(SENSOR_MAGIC, 5)

#define DEFAULT_RATE_MS     1000
#define MIN_RATE_MS         10
#define MAX_RATE_MS         10000
#define SAMPLE_BUF_SIZE     64

struct sensor_dev {
    struct cdev cdev;
    struct device *device;
    struct class *sclass;
    dev_t devno;
    struct mutex lock;
    struct timer_list timer;
    int sensor_type;
    int rate_ms;
    int active;
    char last_sample[SAMPLE_BUF_SIZE];
    int sample_len;
    unsigned long sample_count;
};

static struct sensor_dev sdev;

/* ---------- simulated sensor data ---------- */

static int sim_temperature(void)
{
    static int base = 22000;
    int val = base + (jiffies % 500) - 250;
    base += ((jiffies % 7) - 3) * 10;
    if (base > 30000) base = 30000;
    if (base < 15000) base = 15000;
    return val;
}

static int sim_humidity(void)
{
    static int base = 55000;
    int val = base + (jiffies % 800) - 400;
    base += ((jiffies % 5) - 2) * 20;
    if (base > 90000) base = 90000;
    if (base < 20000) base = 20000;
    return val;
}

static int sim_light(void)
{
    return 100 + (jiffies % 9900);
}

static int sim_accel(int axis)
{
    int base;
    switch (axis) {
    case 0: base = 100;  break;
    case 1: base = -50;  break;
    default: base = 9800; break;
    }
    return base + (int)(jiffies % 200) - 100;
}

/* ---------- timer callback ---------- */

static void sensor_timer_cb(struct timer_list *t)
{
    struct sensor_dev *dev = from_timer(dev, t, timer);
    int val;

    mutex_lock(&dev->lock);
    switch (dev->sensor_type) {
    case SENSOR_TEMP:
        val = sim_temperature();
        dev->sample_len = snprintf(dev->last_sample, SAMPLE_BUF_SIZE,
                                   "TEMP: %d.%03d C\n", val / 1000, val % 1000);
        break;
    case SENSOR_HUMID:
        val = sim_humidity();
        dev->sample_len = snprintf(dev->last_sample, SAMPLE_BUF_SIZE,
                                   "HUMID: %d.%03d %%\n", val / 1000, val % 1000);
        break;
    case SENSOR_LIGHT:
        val = sim_light();
        dev->sample_len = snprintf(dev->last_sample, SAMPLE_BUF_SIZE,
                                   "LIGHT: %d lux\n", val);
        break;
    case SENSOR_ACCEL:
        dev->sample_len = snprintf(dev->last_sample, SAMPLE_BUF_SIZE,
                                   "ACCEL: x=%d y=%d z=%d mg\n",
                                   sim_accel(0), sim_accel(1), sim_accel(2));
        break;
    default:
        dev->sample_len = snprintf(dev->last_sample, SAMPLE_BUF_SIZE,
                                   "UNKNOWN sensor type %d\n", dev->sensor_type);
        break;
    }
    dev->sample_count++;

    if (dev->active)
        mod_timer(&dev->timer, jiffies + msecs_to_jiffies(dev->rate_ms));

    mutex_unlock(&dev->lock);
}

/* ---------- file ops ---------- */

static int sensor_open(struct inode *inode, struct file *filp)
{
    struct sensor_dev *dev = container_of(inode->i_cdev, struct sensor_dev, cdev);
    filp->private_data = dev;

    mutex_lock(&dev->lock);
    if (!dev->active) {
        dev->active = 1;
        mod_timer(&dev->timer, jiffies + msecs_to_jiffies(dev->rate_ms));
    }
    mutex_unlock(&dev->lock);

    pr_info("sensor: opened (type=%d, rate=%dms)\n", dev->sensor_type, dev->rate_ms);
    return 0;
}

static int sensor_release(struct inode *inode, struct file *filp)
{
    pr_info("sensor: closed\n");
    return 0;
}

static ssize_t sensor_read(struct file *filp, char __user *ubuf,
                           size_t count, loff_t *ppos)
{
    struct sensor_dev *dev = filp->private_data;
    ssize_t ret;

    mutex_lock(&dev->lock);
    if (dev->sample_len == 0) {
        mutex_unlock(&dev->lock);
        return 0;
    }
    if (*ppos >= dev->sample_len) {
        mutex_unlock(&dev->lock);
        return 0;
    }
    if (count > dev->sample_len - *ppos)
        count = dev->sample_len - *ppos;

    if (copy_to_user(ubuf, dev->last_sample + *ppos, count)) {
        mutex_unlock(&dev->lock);
        return -EFAULT;
    }
    *ppos += count;
    ret = count;
    mutex_unlock(&dev->lock);

    return ret;
}

static ssize_t sensor_write(struct file *filp, const char __user *ubuf,
                            size_t count, loff_t *ppos)
{
    struct sensor_dev *dev = filp->private_data;
    char kbuf[32];
    int type;

    if (count > sizeof(kbuf) - 1)
        count = sizeof(kbuf) - 1;

    if (copy_from_user(kbuf, ubuf, count))
        return -EFAULT;
    kbuf[count] = '\0';

    if (kstrtoint(kbuf, 10, &type) == 0 && type >= 0 && type <= SENSOR_ACCEL) {
        mutex_lock(&dev->lock);
        dev->sensor_type = type;
        dev->sample_len = 0;
        mutex_unlock(&dev->lock);
        pr_info("sensor: type set to %d via write\n", type);
    } else {
        pr_info("sensor: write ignored, valid types 0-%d\n", SENSOR_ACCEL);
    }

    return count;
}

static long sensor_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
    struct sensor_dev *dev = filp->private_data;
    int tmp;

    switch (cmd) {
    case SENSOR_SET_TYPE:
        if (copy_from_user(&tmp, (int __user *)arg, sizeof(tmp)))
            return -EFAULT;
        if (tmp < 0 || tmp > SENSOR_ACCEL)
            return -EINVAL;
        mutex_lock(&dev->lock);
        dev->sensor_type = tmp;
        dev->sample_len = 0;
        mutex_unlock(&dev->lock);
        break;

    case SENSOR_GET_TYPE:
        tmp = dev->sensor_type;
        if (copy_to_user((int __user *)arg, &tmp, sizeof(tmp)))
            return -EFAULT;
        break;

    case SENSOR_SET_RATE:
        if (copy_from_user(&tmp, (int __user *)arg, sizeof(tmp)))
            return -EFAULT;
        if (tmp < MIN_RATE_MS || tmp > MAX_RATE_MS)
            return -EINVAL;
        mutex_lock(&dev->lock);
        dev->rate_ms = tmp;
        if (dev->active)
            mod_timer(&dev->timer, jiffies + msecs_to_jiffies(dev->rate_ms));
        mutex_unlock(&dev->lock);
        break;

    case SENSOR_GET_RATE:
        tmp = dev->rate_ms;
        if (copy_to_user((int __user *)arg, &tmp, sizeof(tmp)))
            return -EFAULT;
        break;

    case SENSOR_RESET:
        mutex_lock(&dev->lock);
        dev->sensor_type = SENSOR_TEMP;
        dev->rate_ms = DEFAULT_RATE_MS;
        dev->sample_len = 0;
        dev->sample_count = 0;
        mutex_unlock(&dev->lock);
        pr_info("sensor: reset\n");
        break;

    default:
        return -ENOTTY;
    }

    return 0;
}

static const struct file_operations sensor_fops = {
    .owner          = THIS_MODULE,
    .open           = sensor_open,
    .release        = sensor_release,
    .read           = sensor_read,
    .write          = sensor_write,
    .unlocked_ioctl = sensor_ioctl,
};

/* ---------- module init / exit ---------- */

static int __init sensor_init(void)
{
    int ret;

    mutex_init(&sdev.lock);
    timer_setup(&sdev.timer, sensor_timer_cb, 0);
    sdev.sensor_type = SENSOR_TEMP;
    sdev.rate_ms     = DEFAULT_RATE_MS;
    sdev.active      = 0;

    ret = alloc_chrdev_region(&sdev.devno, 0, 1, DEVICE_NAME);
    if (ret < 0) {
        pr_err("sensor: alloc_chrdev_region failed\n");
        return ret;
    }

    sdev.sclass = class_create(CLASS_NAME);
    if (IS_ERR(sdev.sclass)) {
        ret = PTR_ERR(sdev.sclass);
        goto err_unregister;
    }

    cdev_init(&sdev.cdev, &sensor_fops);
    sdev.cdev.owner = THIS_MODULE;

    ret = cdev_add(&sdev.cdev, sdev.devno, 1);
    if (ret < 0) {
        pr_err("sensor: cdev_add failed\n");
        goto err_class;
    }

    sdev.device = device_create(sdev.sclass, NULL, sdev.devno, NULL, DEVICE_NAME);
    if (IS_ERR(sdev.device)) {
        ret = PTR_ERR(sdev.device);
        goto err_cdev;
    }

    pr_info("sensor: loaded (major=%d, minor=%d)\n",
            MAJOR(sdev.devno), MINOR(sdev.devno));
    return 0;

err_cdev:
    cdev_del(&sdev.cdev);
err_class:
    class_destroy(sdev.sclass);
err_unregister:
    unregister_chrdev_region(sdev.devno, 1);
    return ret;
}

static void __exit sensor_exit(void)
{
    del_timer_sync(&sdev.timer);
    device_destroy(sdev.sclass, sdev.devno);
    cdev_del(&sdev.cdev);
    class_destroy(sdev.sclass);
    unregister_chrdev_region(sdev.devno, 1);
    pr_info("sensor: unloaded\n");
}

module_init(sensor_init);
module_exit(sensor_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("EMBEDDED");
MODULE_DESCRIPTION("Simulated sensor character device driver");
MODULE_VERSION("1.0");
