function [left, right] = load_pair(filename)

left = csvread(filename);
right = csvread(strrep(filename, "0.txt", "1.txt"));

end
