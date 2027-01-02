"""Where the head sits on the body: local (face.py) <-> world."""
import numpy as np
AT, SIZE, PITCH = np.array((0.690, 0, 0.805)), 1.12, np.radians(9)                # leaning down by PITCH
R = np.array(((np.cos(PITCH), 0, np.sin(PITCH)), (0, 1, 0), (-np.sin(PITCH), 0, np.cos(PITCH))))
CUT = 0.322                                                                  # the body's mesh ends here, the head's begins
world = lambda p: np.asarray(p) @ R.T * SIZE + AT
local = lambda p: (np.asarray(p) - AT) @ R / SIZE
