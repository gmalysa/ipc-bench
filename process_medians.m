path_prefix = "data/ryzen-single";

modes = ["m", "p", "t", "x"];
labels = {'shm atomic ipc', 'sockpair ipc', 'shm atomic threads', 'sema threads'};

medians = [];

sizes = [64, 128, 256, 512, 1024, 2048, 4096, 8192];

for c_size = sizes
  c_size
  size_medians = [];
  for m = 1:size(modes, 2)
    d = strcat(path_prefix, "/", sprintf("%d", c_size), "/mode_", modes(m), "/");

    files = ls(d);
    local_medians = zeros(1, size(files, 1));
    for i = 1:size(files, 1)
      data = csvread(strcat(d, files(i, :)));
      local_medians(1, i) = median(sort(data));
    end
    size_medians = [size_medians; mean(local_medians)];
  end
  medians = [medians, size_medians];
end

medians'
