import pandas as pd
import numpy as np
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import StandardScaler, MinMaxScaler
from torchvision import transforms
from PIL import Image

def test_1():
    df = pd.DataFrame({
        "feature": range(1000),
        "label": [0] * 500 + [1] * 200 + [2] * 200 + [3] * 100,
        "label_2": [0] * 400 + [1] * 300 + [2] * 200 + [3] * 100
    })


    train_df, tmp = train_test_split(df, test_size=0.3, random_state=42, stratify=df["label"])
    val_df, test_df = train_test_split(tmp, test_size=0.5, random_state=42, stratify=tmp["label"])

    print(len(train_df), len(val_df), len(test_df))
    print("Train:\n", train_df["label"].value_counts())
    print("Val:\n", val_df["label"].value_counts())
    print("Test:\n", test_df["label"].value_counts())

    print(test_df)


def test_2():
    b = [[23, 36], [44, 34], [26, 17]]

    arg = np.array(b)

    std = StandardScaler()
    mm = MinMaxScaler()

    f1 = std.fit_transform(b)
    f2 = mm.fit_transform(b)

    print(f1)
    print(f2)


def test_3():
    img = Image.open("fox.jpg").convert("RGB")

    t = transforms.ToTensor()(img)
    print(t.shape)     # torch.Size([3, 32, 32]) — 3 канала, 32×32
    print(t.dtype)     # torch.float32
    print(t.min(), t.max())   # значения в [0, 1]
    
#    res_img = img.resize((32, 32))   
#    res_img.show()

def test_4():
    
    size = 10
    x = np.random.rand(size, 4)
    y = np.random.randint(0, 3, size=size)

    print(x)
    print("--------")
    print(y)


test_4()




