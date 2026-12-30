// SPDX-License-Identifier: GPL-2.0
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/idr.h>
#include <linux/kref.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/compat.h>
#include "ybimu_uapi.h"
#include "ybimu.h"

struct yb_attr {
	struct device_attribute attr;
	u8 func;
	u8 len;
	unsigned int timeout_ms;
};

static ssize_t yb_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	struct yb_attr *a = container_of(attr, struct yb_attr, attr);
	struct yb_device *yb = dev_get_drvdata(dev);
	u8 data[18];
	int ret;

	mutex_lock(&yb->lock);
	if (a->func == YB_STATE)
		ret = sprintf(buf, "%d\n", yb->calibration_state);
	else {
		ret = yb->read(dev, a->func, data, a->len);
		if (!ret) {
			if (a->func == YB_VERSION)
				ret = sprintf(buf, "%u.%u.%u\n", data[0], data[1], data[2]);
			else
				ret = sprintf(buf, "%*phN\n", a->len, data);
		}
	}
	mutex_unlock(&yb->lock);
	return ret;
}

static int yb_control(struct device *dev, const struct yb_attr *a, int val)
{
	struct yb_device *yb = dev_get_drvdata(dev);
	int ret;
	switch (a->func) {
	case YB_ALGO:
		if (val != 6 && val != 9)
			return -EINVAL;
		break;
	case YB_RATE:
		if (!yb->has_report_rate)
			return -EOPNOTSUPP;
		val = clamp(val, 10, 100);
		break;
	case YB_TEMP:
		if (val < -5000 || val > 5000)
			return -ERANGE;
		break;
	default:
		if (val != 1)
			return -EINVAL;
	}
	mutex_lock(&yb->lock);
	ret = yb->command(dev, a->func, val, a->timeout_ms);
	if (a->timeout_ms)
		yb->calibration_state = ret;
	else if (!ret)
		msleep(1000);
	mutex_unlock(&yb->lock);
	return ret;
}

static ssize_t yb_store(struct device *dev, struct device_attribute *attr,
			const char *buf, size_t count)
{
	struct yb_attr *a = container_of(attr, struct yb_attr, attr);
	int val, ret = kstrtoint(buf, 10, &val);

	if (!ret)
		ret = yb_control(dev, a, val);
	if (ret < 0)
		return ret;
	return count;
}

#define YB_RO(name, cmd, size) \
	static struct yb_attr name = { __ATTR(name, 0444, yb_show, NULL), cmd, size, 0 }
#define YB_WO(name, cmd, ms) \
	static struct yb_attr name = { __ATTR(name, 0200, NULL, yb_store), cmd, 0, ms }
YB_RO(version, YB_VERSION, 3);
YB_RO(raw, YB_RAW, 18);
YB_RO(quaternion, YB_QUAT, 16);
YB_RO(euler, YB_EULER, 12);
YB_RO(baro, YB_BARO, 16);
YB_RO(calibration_state, YB_STATE, 0);
YB_WO(algorithm, YB_ALGO, 0);
YB_WO(calibrate_imu, YB_IMU, 7000);
YB_WO(calibrate_mag, YB_MAG, 120000);
YB_WO(calibrate_temp, YB_TEMP, 2000);
YB_WO(reset_user_data, YB_RESET, 0);
YB_WO(report_rate, YB_RATE, 0);

static struct attribute *yb_attrs[] = {
	&version.attr.attr, &raw.attr.attr, &quaternion.attr.attr,
	&euler.attr.attr, &baro.attr.attr, &calibration_state.attr.attr,
	&algorithm.attr.attr, &calibrate_imu.attr.attr, &calibrate_mag.attr.attr,
	&calibrate_temp.attr.attr, &reset_user_data.attr.attr, &report_rate.attr.attr, NULL
};

static umode_t yb_visible(struct kobject *kobj, struct attribute *attr, int index)
{
	struct yb_device *yb = dev_get_drvdata(kobj_to_dev(kobj));

	if (attr == &report_rate.attr.attr && !yb->has_report_rate)
		return 0;
	return attr->mode;
}

static const struct attribute_group yb_group = {
	.name = "ybimu", .attrs = yb_attrs, .is_visible = yb_visible,
};

/* An open fd may outlive the bus driver's devm allocations. */
struct yb_node {
	struct miscdevice misc;
	struct kref refs;
	struct mutex guard;
	struct device *dev;
	int id;
	char name[24];
};
static DEFINE_IDA(yb_ids);

static void yb_free(struct kref *refs)
{
	kfree(container_of(refs, struct yb_node, refs));
}

static int yb_open(struct inode *inode, struct file *file)
{
	struct yb_node *n = container_of(file->private_data, struct yb_node, misc);

	kref_get(&n->refs);
	file->private_data = n;
	return nonseekable_open(inode, file);
}

static int yb_release(struct inode *inode, struct file *file)
{
	struct yb_node *n = file->private_data;

	kref_put(&n->refs, yb_free);
	return 0;
}

static ssize_t yb_sample(struct file *file, char __user *buf, size_t count, loff_t *pos)
{
	struct yb_node *n = file->private_data;
	struct ybimu_frame frame;
	struct yb_device *yb;
	int ret;

	if (!count)
		return 0;
	if (count < sizeof(frame))
		return -EINVAL;
	mutex_lock(&n->guard);
	if (!n->dev) {
		mutex_unlock(&n->guard);
		return -ENODEV;
	}
	yb = dev_get_drvdata(n->dev);
	mutex_lock(&yb->lock);
	ret = yb->read(n->dev, YB_RAW, frame.raw, sizeof(frame.raw));
	if (!ret)
		ret = yb->read(n->dev, YB_QUAT, frame.quaternion, sizeof(frame.quaternion));
	if (!ret)
		ret = yb->read(n->dev, YB_EULER, frame.euler, sizeof(frame.euler));
	if (!ret)
		ret = yb->read(n->dev, YB_BARO, frame.baro, sizeof(frame.baro));
	mutex_unlock(&yb->lock);
	mutex_unlock(&n->guard);
	if (ret)
		return ret;
	if (copy_to_user(buf, &frame, sizeof(frame)))
		return -EFAULT;
	return sizeof(frame);
}

static long yb_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct yb_node *n = file->private_data;
	void __user *ptr = (void __user *)arg;
	const struct yb_attr *a;
	struct yb_device *yb;
	u8 data[18];
	s32 val = 1;
	int ret;

	switch (cmd) {
	case YB_GET_VERSION: a = &version; break;
	case YB_GET_RAW: a = &raw; break;
	case YB_GET_QUAT: a = &quaternion; break;
	case YB_GET_EULER: a = &euler; break;
	case YB_GET_BARO: a = &baro; break;
	case YB_SET_ALGO: a = &algorithm; break;
	case YB_SET_RATE: a = &report_rate; break;
	case YB_CAL_TEMP: a = &calibrate_temp; break;
	case YB_CAL_IMU: a = &calibrate_imu; break;
	case YB_CAL_MAG: a = &calibrate_mag; break;
	case YB_RESET_DATA: a = &reset_user_data; break;
	default: return -ENOTTY;
	}
	if (!(file->f_mode & (a->len ? FMODE_READ : FMODE_WRITE)))
		return -EBADF;
	if (_IOC_DIR(cmd) == _IOC_WRITE && copy_from_user(&val, ptr, sizeof(val)))
		return -EFAULT;
	mutex_lock(&n->guard);
	if (!n->dev) {
		ret = -ENODEV;
	} else if (a->len) {
		yb = dev_get_drvdata(n->dev);
		mutex_lock(&yb->lock);
		ret = yb->read(n->dev, a->func, data, a->len);
		mutex_unlock(&yb->lock);
	} else {
		ret = yb_control(n->dev, a, val);
	}
	mutex_unlock(&n->guard);
	if (!ret && a->len && copy_to_user(ptr, data, a->len))
		return -EFAULT;
	return ret;
}

#ifdef CONFIG_COMPAT
static long yb_compat(struct file *file, unsigned int cmd, unsigned long arg)
{
	return yb_ioctl(file, cmd, (unsigned long)compat_ptr(arg));
}
#endif

static const struct file_operations yb_fops = {
	.owner = THIS_MODULE,
	.open = yb_open,
	.release = yb_release,
	.read = yb_sample,
	.unlocked_ioctl = yb_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = yb_compat,
#endif
};

static void yb_disconnect(void *data)
{
	struct yb_node *n = data;

	misc_deregister(&n->misc);
	mutex_lock(&n->guard);
	n->dev = NULL;
	mutex_unlock(&n->guard);
	ida_free(&yb_ids, n->id);
	kref_put(&n->refs, yb_free);
}

int yb_register(struct device *dev, struct yb_device *yb)
{
	struct yb_node *n;
	int ret;

	mutex_init(&yb->lock);
	yb->calibration_state = -ENODATA;
	dev_set_drvdata(dev, yb);
	ret = devm_device_add_group(dev, &yb_group);
	if (ret)
		return ret;
	n = kzalloc(sizeof(*n), GFP_KERNEL);
	if (!n)
		return -ENOMEM;
	n->id = ida_alloc(&yb_ids, GFP_KERNEL);
	if (n->id < 0) {
		ret = n->id;
		kfree(n);
		return ret;
	}
	kref_init(&n->refs);
	mutex_init(&n->guard);
	n->dev = dev;
	snprintf(n->name, sizeof(n->name), "ybimu%d", n->id);
	n->misc.name = n->name;
	n->misc.parent = dev;
	n->misc.minor = MISC_DYNAMIC_MINOR;
	n->misc.fops = &yb_fops;
	n->misc.mode = 0600;
	ret = misc_register(&n->misc);
	if (ret) {
		ida_free(&yb_ids, n->id);
		kfree(n);
		return ret;
	}
	return devm_add_action_or_reset(dev, yb_disconnect, n);
}
EXPORT_SYMBOL_GPL(yb_register);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("YB IMU sysfs and character device interfaces");
