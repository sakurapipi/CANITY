"""Real production map + action harness; delegates compilation to common verified-dependency runner."""
import sys
from run_facilities260_target import main
if __name__=='__main__':
    sys.argv.extend(['--lane','p5world'])
    main()
