"""Inside Blender: light meshes of the teeth and the tongue, shared by everyone."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import look, tomesh
from made import load, MADE
done = lambda n: os.path.exists(os.path.join(MADE, n + "_mesh.npz")) and os.path.getmtime(os.path.join(MADE, n + "_mesh.npz")) > os.path.getmtime(os.path.join(MADE, n + ".npy"))
for n, c in (("teeth_upper", 9000), ("teeth_lower", 8000), ("tongue", 1600)):
    if done(n): continue
    look.empty(); o = tomesh.light(n, load(n), c, lazy=0.1); tomesh.flatten(o); print("MESH", n, *tomesh.write(o, os.path.join(MADE, n + "_mesh.npz")), flush=True)
