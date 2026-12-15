"""Run the supported NAM trainer in one isolated, cancellable child process."""

import contextlib
import importlib.metadata
import os
from pathlib import Path
import sys
import traceback


def train(folder: Path, delay: int, epochs: int) -> None:
    """Train a mono LSTM and reserve both copies of the v3 validation passage."""
    if importlib.metadata.version("neural-amp-modeler") != "0.13.0":
        raise RuntimeError("Choose a Python environment with neural-amp-modeler 0.13.0.")

    # Bound CPU use so a local training job leaves threads for the DAW and audio driver.
    os.environ["OMP_NUM_THREADS"] = "2"
    os.environ["MKL_NUM_THREADS"] = "2"
    os.environ["MPLBACKEND"] = "Agg"
    # Keep the headless import cache in this run's disposable directory.
    os.environ["MPLCONFIGDIR"] = str(folder / "matplotlib")
    import torch
    from nam.train.full import main

    torch.set_num_threads(2)
    torch.set_num_interop_threads(1)
    data = {
        "common": {
            "x_path": str(folder / "training.wav"),
            "y_path": str(folder / "response.wav"),
            "delay": delay,
        },
        # v3 repeats the last nine seconds at the beginning. Exclude both copies from fitting.
        "train": {"start_seconds": 10, "stop_seconds": -9, "ny": 8192},
        "validation": {"start_seconds": -9, "ny": None},
    }
    model = {
        "net": {
            "name": "LSTM",
            "config": {
                "hidden_size": 16,
                "num_layers": 1,
                "train_burn_in": 512,
                "train_truncate": 1024,
            },
        },
        "loss": {"val_loss": "esr", "mask_first": 512},
        "optimizer": {"lr": 0.004},
        "lr_scheduler": {"class": "ExponentialLR", "kwargs": {"gamma": 0.99}},
    }
    learning = {
        "train_dataloader": {"batch_size": 8, "shuffle": True, "num_workers": 0},
        "val_dataloader": {"num_workers": 0},
        "trainer": {
            "accelerator": "cpu",
            "devices": 1,
            "max_epochs": epochs,
            "logger": False,
            "enable_model_summary": False,
        },
    }
    print("Cyfrin training started", flush=True)
    main(data, model, learning, folder, no_show=True, make_plots=False)


def run(folder: Path, delay: int, epochs: int) -> int:
    """Write progress to a file so the app can poll without a blocking pipe read."""
    with (folder / "trainer.log").open("w", encoding="utf-8", buffering=1) as log:
        with contextlib.redirect_stdout(log), contextlib.redirect_stderr(log):
            try:
                train(folder, delay, epochs)
            except importlib.metadata.PackageNotFoundError:
                print("The selected Python environment needs neural-amp-modeler 0.13.0.")
                return 1
            except ModuleNotFoundError as error:
                if error.name in ("tkinter", "_tkinter"):
                    print("The NAM trainer imports Tkinter. Choose a Python environment with Tk support.")
                else:
                    traceback.print_exc()
                return 1
            except Exception:
                traceback.print_exc()
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(run(Path(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])))
