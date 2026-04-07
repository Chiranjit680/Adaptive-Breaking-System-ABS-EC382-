import torch
import torch.nn as nn
import time
from collections import deque


class LSTMModel(nn.Module):
    def __init__(self, n_features=3, hidden_size=64, num_layers=3, output_size=1):
        super(LSTMModel, self).__init__()

        self.device = torch.device('cuda' if torch.cuda.is_available() else 'cpu')
        self.hidden_size = hidden_size
        self.num_layers = num_layers

        self.lstm = nn.LSTM(
            input_size=n_features,
            hidden_size=hidden_size,
            num_layers=num_layers,
            batch_first=True
        )
        self.fc = nn.Linear(hidden_size, output_size)
        self.to(self.device)

    def forward(self, x):
        x = x.to(self.device)
        h0 = torch.zeros(self.num_layers, x.size(0), self.hidden_size).to(self.device)
        c0 = torch.zeros(self.num_layers, x.size(0), self.hidden_size).to(self.device)
        out, _ = self.lstm(x, (h0, c0))
        out = out[:, -1, :]
        return self.fc(out)


def load_model(path='abs_model.pth'):
    model = LSTMModel()
    try:
        state_dict = torch.load(path, map_location=model.device, weights_only=True)
    except TypeError:
        state_dict = torch.load(path, map_location=model.device)

    model.load_state_dict(state_dict)
    model.eval()
    return model


def realtime_predict_loop(
    model,
    data_source,
    seq_len=10,
    scaler=None,
    on_prediction=None,
    poll_interval=0.1
):
    """
    Run a real-time inference loop.

    Args:
        model:          Trained LSTMModel instance.
        data_source:    Callable returning [distance, speed, accel], or None to skip.
        seq_len:        Sequence length expected by the model.
        scaler:         Optional sklearn-style scaler with a .transform() method.
        on_prediction:  Optional callback(prediction: float). Defaults to print.
        poll_interval:  Seconds to sleep between reads.
    """
    model.eval()
    device = model.device

    # deque auto-drops oldest entries once maxlen is reached — no manual pop needed
    buffer = deque(maxlen=seq_len)

    if on_prediction is None:
        on_prediction = lambda pred: print(f"Prediction: {pred:.4f}")

    print("Starting real-time prediction loop. Press Ctrl+C to stop.")

    try:
        while True:
            new_point = data_source()

            if new_point is None:
                time.sleep(poll_interval)
                continue

            buffer.append(new_point)

            # Wait until buffer is full
            if len(buffer) < seq_len:
                time.sleep(poll_interval)
                continue

            x = torch.tensor(list(buffer), dtype=torch.float32)

            if scaler:
                x = torch.tensor(scaler.transform(x.numpy()), dtype=torch.float32)

            x = x.unsqueeze(0).to(device)  # (1, seq_len, n_features)

            with torch.no_grad():
                prediction = model(x).item()

            on_prediction(prediction)
            time.sleep(poll_interval)

    except KeyboardInterrupt:
        print("\nStopped by user.")