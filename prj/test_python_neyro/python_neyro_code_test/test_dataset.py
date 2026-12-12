import numpy as np
import torch
from torch.utils.data import Dataset, DataLoader


class MyDataset(Dataset):
    def __init__(self, X, y):
        self.X = torch.tensor(X, dtype=torch.float32)
        self.y = torch.tensor(y, dtype=torch.long)

    def __len__(self):
        return len(self.X)

    def __getitem__(self, i):
        return self.X[i], self.y[i]


X = np.random.rand(10, 4)
y = np.random.randint(0, 3, size=10)  

ds = MyDataset(X, y)
print("Длинна датасета:", len(ds))
print("Первый элемент датасета:", ds[0])

loader = DataLoader(ds, batch_size=10, shuffle=True)

# Возьмем один батч
X_batch, y_batch = next(iter(loader))
print(X_batch.shape)
print(y_batch.shape)
