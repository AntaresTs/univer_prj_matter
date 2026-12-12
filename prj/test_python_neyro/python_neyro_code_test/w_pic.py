import os, re
import torch
from torchvision import transforms
from torch.utils.data import Dataset
from PIL import Image

class picSet(Dataset):
    def __init__(self, pic_dir:str, transform=None):
        self.pic_dir:str = pic_dir
        self.transform = transform

        # self.data = []
        self.image_paths = []
        self.image_tags = []

        for dpath, dname, filenames in os.walk(self.pic_dir):
            for file in filenames:
                category = re.sub(self.pic_dir + "/", '', dpath).split("/")

                self.image_paths.append(os.path.join(dpath, file))
                self.image_tags.append(category)

        self._tegs_formater()


    def _tegs_formater(self):
        """
        Создает необходимые переменные для последующей обработки тегов
        """
        full_tag_list = [tag for tags_l in self.image_tags for tag in tags_l]
        full_tag_list = list(set(full_tag_list))

        self.tags2idx = {tag:i for i, tag in enumerate(full_tag_list)}        
        self.num_tags = len(self.tags2idx)

    def _teg_normalize(self, i):
        """
        Нормализует теги, делая из них тензор
        """
        
        label = torch.zeros(self.num_tags, dtype = torch.float)

        for tag in self.image_tags[i]:
            if tag not in self.tags2idx:
                raise ValueError(f"Неизвестный тег: {tag}")

            label[self.tags2idx[tag]] = 1.0

        return label

        pass

    def __len__(self):
        return len(self.image_paths)

    def __getitem__(self, i):
        img = Image.open(self.image_paths[i]).convert("RGB")

        if self.transform:
            img = self.transform(img)

        label = self._teg_normalize(i)

        return img, label




def pic_normalize(pic, size_W=100, size_H=100):
    print("Параметры входной картинки:")
    print("Size (W, H):", pic.size)
    print(f"Chanals: {len(pic.getbands())} ({pic.mode})")

    ## Конвертируем в RGB
    pic = pic.convert("RGB")

    ## Нормализируем размер
    pic = pic.resize((size_W, size_H))

    ## Дальше превращаем в тензор
    to_tensor = transforms.ToTensor()
    t = to_tensor(pic)

    print(t)


if __name__ == "__main__":
    c = picSet("data/pic_dataset")

    print(f"Количество тегов: {c.num_tags}")

    for i in range(20):
        _, tags = c[i]

        print(tags)
