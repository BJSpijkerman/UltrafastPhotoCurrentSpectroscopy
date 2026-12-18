
## Experimental control

|                         | Task                               | Description                                                                                                                                                                                                                        |
| ----------------------- | ---------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| <input type="checkbox"> | Construct GlazAPI                  | Construct a Python wrapper around the Glaz C API in preparation for new student coming in November.                                                                                                                                |
| <input type="checkbox"> | [[LineScan_II.py]] class           | Write a high-level class to control the Glaz Linescan V2 camera. and GLAZ_PD                                                                                                                                                       |
| <input type="checkbox"> | Develop high level control classes | LineScan_II, GLAZ_PD                                                                                                                                                                                                               |
| <input type="checkbox"> | Create GUI apps                    | For ultimate accessibility three GUI application should be created to use the DeviceFactory to create one specific device and control it graphically, graph and store obtained data. This should be done for: LineScan_II, GLAZ_PD |
| <input type="checkbox"> | Box car device                     | A driver and high level class need to be contructed in the LabControl package, also the relevant firmware needs to be created.                                                                                                     |
|                         | Device Driver updates              | Add loggers to the device drivers.                                                                                                                                                                                                 |
|                         | Experiment UI update               | add text bases progress feedback (i/ N) steps (j/ M) cycles and automatic file and directory generation from time and measurement name                                                                                             |
|                         | Refactoring                        | Refactor the code using interface pattern abstractions for a cleaner and more consistent interface (Add device loggers!)                                                                                                           |

## Simulation

| Completion              | Task                                             | Description                                                                                                                             |
| ----------------------- | ------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------- |
| <input type="checkbox"> | Document TTMgold simulation                      | The code for the two-temperature model of gold should be properly documented.                                                           |
| <input type="checkbox"> | Finish stage 1 of TTMsilicon model               | The two-temperature model for silicon should be checked and calculations for the dielectric function and conductivity need to be added. |
| <input type="checkbox"> | Expand TTMsilicon model to be spatially resolved | I want to make a spatially resolved version of this model because I think it will be neat.                                              |
| <input type="checkbox"> | Document TTMsilicon                              | The code for the silicon model should of course also be documented.                                                                     |

## Documentation & Notes

| Completion              | Task                | Description                                                                                             |
| ----------------------- | ------------------- | ------------------------------------------------------------------------------------------------------- |
| <input type="checkbox"> | Optical setup       | The optical setup should be explained and documented.                                                   |
| <input type="checkbox"> | Hot carrier physics | I want to make some notes about hot carrier physics and its theoretical/ phenomenological descriptions. |
| <input type="checkbox"> | Papers summaries    | I should also add more paper summaries for Gold and Silicon to link to in the simulation notes          |
| <input type="checkbox"> | Ionnis's excersice  | Transfer Ioannis's excersice on transmission/ reflection on the sample and substrate.                   |
|                         | Writing thesis      | Start writing parts of the thesis. Mainly experimental setup, Two temperature modeling and theory.      |

# Stage issues

| Task          | Description                                          |
| ------------- | ---------------------------------------------------- |
| Finish design | Send design to Peter vd Belt to manufacture the part |

# OPTP analysis

| Task          | Description                                                                                      |
| ------------- | ------------------------------------------------------------------------------------------------ |
| Analysis code | Understand and better improve analysis code (add cli interface with arguments for chopper phase) |


# List of not implemented commands for the SR830
- RSLP          --> Does the RSLP? give back the whole as a string or should I use RSLP? {i}







- DDEF
- FPOP
- OEXP
- AOFF **
- OAUX
- AUXV

- OUTX
- OVRM
- KCLK
- ALRM
- SSET
- RSET

- SRAT
- SEND
- TRIG
- TSTR
- STRT
- PAUS
- REST

- OUTR
- OAUX
- SPTS
- TRCA
- TRCB
- TRCL
- FAST
- STRD

- \*RST
- LOCL
- OVRM
- TRIG
- \*CLS
- \*PSC
- 