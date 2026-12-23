use std::{fs, io};

fn main() -> io::Result<()> {
    let count: usize = io::read_to_string(io::stdin())?.trim().parse().unwrap();
    fs::create_dir("small-files.d")?;
    for i in 0..count {
        fs::write(format!("small-files.d/{i}"), format!("record {i}\n"))?;
    }
    let mut total = 0;
    for i in 0..count {
        let path = format!("small-files.d/{i}");
        total += fs::read(&path)?.len();
        fs::remove_file(&path)?;
    }
    fs::remove_dir("small-files.d")?;
    println!("{count} files, {total} bytes");
    Ok(())
}
