import random
from model_inference import load_model, realtime_predict_loop
from ser_data import read_arduino


def fake_data():
    """Synthetic data source for testing without hardware."""
    return [
        random.uniform(5, 50),    # distance
        random.uniform(0, 100),   # speed
        random.uniform(-5, 5)     # acceleration
    ]


if __name__ == "__main__":
    model = load_model('abs_model.pth')

    # Swap fake_data → arduino for real hardware
    # arduino = ArduinoReader(port='COM3', baud=9600)
    # realtime_predict_loop(model, arduino)
    

    realtime_predict_loop(model, read_arduino)