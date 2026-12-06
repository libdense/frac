// SPDX-License-Identifier: MIT OR GPL-2.0-only
/*
 * virtio_softspace.c — VirtIO Transport Driver for Host GPU Pass H Cavities
 *                      and Co-Rotating HTTPC02 Boundary Frames (`0x5353`)
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/scatterlist.h>
#include <linux/virtio.h>
#include <linux/virtio_config.h>
#include <linux/completion.h>

#include "softspace_cavity.h"

#define VIRTIO_SOFTSPACE_CMD_SEAL       1U
#define VIRTIO_SOFTSPACE_CMD_DEPTH_PASS 2U
#define VIRTIO_SOFTSPACE_CMD_UNCOMPUTE  3U
#define VIRTIO_SOFTSPACE_CMD_HTTPC02    4U

struct virtio_softspace_req {
	__le32 cmd;
	__le32 page_ordinal;
	__le32 depth_steps;
	__le32 flags;
};

struct virtio_softspace_resp {
	__le32 status;
	__le32 decode_errors;
	__le64 residual_byte_delta;
	u8     merkle_root[32];
	u8     httpc02_sync_root[32];
};

struct virtio_softspace_priv {
	struct virtio_device *vdev;
	struct virtqueue *vq;
	spinlock_t lock;
	struct completion done;
};

static void virtio_softspace_vq_cb(struct virtqueue *vq)
{
	struct virtio_softspace_priv *priv = vq->vdev->priv;
	unsigned int len;
	unsigned long flags;

	spin_lock_irqsave(&priv->lock, flags);
	while (virtqueue_get_buf(vq, &len) != NULL)
		complete(&priv->done);
	spin_unlock_irqrestore(&priv->lock, flags);
}

static int virtio_softspace_submit(struct virtio_softspace_priv *priv, u32 cmd, u32 depth_d)
{
	struct virtio_softspace_req *req;
	struct virtio_softspace_resp *resp;
	struct scatterlist sg_out, sg_in, *sgs[2];
	unsigned long flags;
	int err;

	req = kzalloc(sizeof(*req), GFP_KERNEL);
	resp = kzalloc(sizeof(*resp), GFP_KERNEL);
	if (!req || !resp) {
		kfree(req);
		kfree(resp);
		return -ENOMEM;
	}

	req->cmd = cpu_to_le32(cmd);
	req->depth_steps = cpu_to_le32(depth_d);
	sg_init_one(&sg_out, req, sizeof(*req));
	sg_init_one(&sg_in, resp, sizeof(*resp));
	sgs[0] = &sg_out;
	sgs[1] = &sg_in;

	reinit_completion(&priv->done);
	spin_lock_irqsave(&priv->lock, flags);
	err = virtqueue_add_sgs(priv->vq, sgs, 1, 1, req, GFP_ATOMIC);
	if (!err)
		virtqueue_kick(priv->vq);
	spin_unlock_irqrestore(&priv->lock, flags);

	if (!err) {
		wait_for_completion_timeout(&priv->done, msecs_to_jiffies(2000));
		err = le32_to_cpu(resp->status) ? -EIO : 0;
	}

	kfree(req);
	kfree(resp);
	return err;
}

static int virtio_softspace_probe(struct virtio_device *vdev)
{
	struct virtio_softspace_priv *priv;
	int err;

	priv = devm_kzalloc(&vdev->dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	priv->vdev = vdev;
	spin_lock_init(&priv->lock);
	init_completion(&priv->done);
	vdev->priv = priv;

	priv->vq = virtio_find_single_vq(vdev, virtio_softspace_vq_cb, "softspace-vq");
	if (IS_ERR(priv->vq))
		return PTR_ERR(priv->vq);

	virtio_device_ready(vdev);
	err = virtio_softspace_submit(priv, VIRTIO_SOFTSPACE_CMD_SEAL, 16U);
	dev_info(&vdev->dev, "virtio_softspace: Pass H cavity & HTTPC02 boundary online (seal_rc=%d)\n", err);
	return 0;
}

static void virtio_softspace_remove(struct virtio_device *vdev)
{
	virtio_reset_device(vdev);
	vdev->config->del_vqs(vdev);
}

static const struct virtio_device_id id_table[] = {
	{ VIRTIO_ID_SOFTSPACE, VIRTIO_DEV_ANY_ID },
	{ 0 },
};
MODULE_DEVICE_TABLE(virtio, id_table);

static struct virtio_driver virtio_softspace_driver = {
	.driver.name = KBUILD_MODNAME,
	.driver.owner = THIS_MODULE,
	.id_table = id_table,
	.probe = virtio_softspace_probe,
	.remove = virtio_softspace_remove,
};

module_virtio_driver(virtio_softspace_driver);

MODULE_AUTHOR("colony.technology <lmtlssss@colony.technology>");
MODULE_DESCRIPTION("VirtIO Softspace Pass H Cavity & HTTPC02 Driver");
MODULE_LICENSE("Dual MIT/GPL");
