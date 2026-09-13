"""Compatibility entry point for the original Sarge reference authoring pipeline."""
import os,runpy,sys
root=sys.argv[1]
sys.argv += ['--model','sarge','--residual-bones','0','--output',os.path.join(root,'Saved','Modernization')]
runpy.run_path(os.path.join(os.path.dirname(__file__),'fit_player_skeleton.py'),run_name='__main__')
