import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, easel, wear, copy
from made import load, MADE
for n in sys.argv[1:] or ("teeth_upper", "teeth_lower", "tongue"):
    f = load(n); M = np.load(os.path.join(MADE, n + "_mesh.npz")); b = None
    if n != "tongue": b = copy.copy(f); b.d = np.load(os.path.join(MADE, n + "_bare.npy"), mmap_mode="r")
    easel.paint({k: M[k] for k in M.files}, wear.Mouth(f, b), os.path.join(MADE, n), 1024, 0.0003, 0.00015, 2)
