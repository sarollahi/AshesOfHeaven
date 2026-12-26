"""A soft glow for the painted and rendered pictures."""
import numpy as np


def blur(im, s):
    """Three box filters, about s pixels wide, on a small copy when that is wide. im is height, width, colours."""
    k = max(1, int(s / 4)); h, w = im.shape[0] // k * k, im.shape[1] // k * k; a = im[:h, :w].reshape(h // k, k, w // k, k, -1).mean((1, 3)); n = max(1, int(s / k))
    for _ in range(3):
        for ax in (0, 1):
            q = np.concatenate([np.repeat(a.take([0], ax), n + 1, ax), a, np.repeat(a.take([-1], ax), n, ax)], ax).cumsum(ax); m = a.shape[ax]
            a = (q.take(range(2 * n + 1, 2 * n + 1 + m), ax) - q.take(range(0, m), ax)) / (2 * n + 1)
    if k == 1:
        return a
    yy = np.clip((np.arange(im.shape[0]) + .5) / k - .5, 0, a.shape[0] - 1.001); xx = np.clip((np.arange(im.shape[1]) + .5) / k - .5, 0, a.shape[1] - 1.001)
    y0, x0 = yy.astype(int), xx.astype(int); fy, fx = (yy - y0)[:, None, None], (xx - x0)[None, :, None]
    return (a[y0][:, x0] * (1 - fy) * (1 - fx) + a[y0 + 1][:, x0] * fy * (1 - fx) + a[y0][:, x0 + 1] * (1 - fy) * fx + a[y0 + 1][:, x0 + 1] * fy * fx).astype(np.float32)


def save(bpy, name, im, folder):
    """im holds the colours as they are seen, from 0 to 1, first row on top."""
    h, w = im.shape[:2]; im = np.clip(im + (np.random.default_rng(3).random((h, w, 1)) - .5) * .010, 0, 1)
    b = bpy.data.images.new(name, w, h); px = np.ones((h, w, 4), np.float32); px[..., :3] = im[::-1]; b.pixels.foreach_set(px.ravel())
    b.filepath_raw = folder + '/' + name + '.jpg'; b.file_format = 'JPEG'; b.save(quality=94); print('made', name)
